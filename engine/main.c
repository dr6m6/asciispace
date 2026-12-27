#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include "layer.h"
#include "viewporter.h"
#include "render.h"
#include "preview.h"

struct buffer {
    struct wl_buffer *wl;
    uint32_t *pixels;
    int offset;
    int busy;
    struct frame_cache *cache;
};
struct output {
    uint32_t id;
    struct wl_output *out;
    struct wl_surface *surface;
    struct zwlr_layer_surface_v1 *layer;
    struct wp_viewport *viewport;
    struct wl_callback *frame;
    struct buffer buf[2];
    struct hamster pet;
    struct nature_wind wind;
    struct ham_box displayed;
    struct patch flakes[MAX_FLAKES+TRACK_COUNT];
    int flake_count;
    int w,h,width,height,dirty,returning;
    double next,return_start,return_height;
};
static struct output outputs[16];
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct zwlr_layer_shell_v1 *shell;
static struct wp_viewporter *porter;
static int init,ready;
static unsigned long long commits;
#include "pointer.h"

static void release(void *data,struct wl_buffer *b) {
    (void)b;
    ((struct buffer*)data)->busy=0;
}
static const struct wl_buffer_listener listener={release};

// With the optional Noctalia include, the first Wayland buffer doubles
// as its initial lock background until the widget supplies live frames.
static char backdrop_path[4096];
static void remove_backdrop(void) {
    if(*backdrop_path) unlink(backdrop_path);
    *backdrop_path=0;
}
static int backdrop_fd(int w,int h) {
    const char *runtime=getenv("XDG_RUNTIME_DIR");
    if(!runtime || access("lockscreen.toml",F_OK)) return -1;
    char path[sizeof backdrop_path];
    if(snprintf(path,sizeof path,"%s/asciispace-lock-XXXXXX.bmp",runtime)>=(int)sizeof path) return -1;
    int fd=mkstemps(path,4);
    if(fd<0) return -1;
    // Keep XRGB pixels aligned for wl_shm. The two extra bytes are padding.
    uint32_t header[]={56+w*h*4,0,56,40,w,-h,0x200001,0,w*h*4,0,0,0,0};
    if(write(fd,"BM",2)!=2 || write(fd,header,sizeof header)!=sizeof header){
        close(fd);
        unlink(path);
        return -1;
    }
    strcpy(backdrop_path,path);
    return fd;
}

static void allocate(struct buffer *b,int w,int h) {
    int fd=b==&outputs[0].buf[0] ? backdrop_fd(w,h) : -1;
    if(fd>=0) b->offset=56;
    else fd=memfd_create("asciispace",MFD_CLOEXEC);
    int length=w*h*4+b->offset;
    if(fd<0 || ftruncate(fd,length)) {perror("memfd");exit(1);}
    b->cache=calloc(1,sizeof(*b->cache));
    if(!b->cache){perror("frame cache");exit(1);}
    void *base=mmap(NULL,length,PROT_WRITE|PROT_READ,MAP_SHARED,fd,0);
    if(base==MAP_FAILED) {perror("mmap");exit(1);}
    b->pixels=(uint32_t*)((char*)base+b->offset);
    struct wl_shm_pool *pool=wl_shm_create_pool(shm,fd,length);
    close(fd);
    b->wl=wl_shm_pool_create_buffer(pool,b->offset,w,h,w*4,WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    wl_buffer_add_listener(b->wl,&listener,b);
}
static void free_buffers(struct output *o) {
    for(int i=0;i<2;i++){
        struct buffer *b=&o->buf[i];
        if(!b->wl) continue;
        wl_buffer_destroy(b->wl);
        free(b->cache);
        munmap((char*)b->pixels-b->offset,o->w*o->h*4+b->offset);
        if(b->offset) remove_backdrop();
        *b=(struct buffer){0};
    }
}
static void frame_done(void *data,struct wl_callback *cb,uint32_t ms) {
    (void)ms;
    ((struct output*)data)->frame=NULL;
    wl_callback_destroy(cb);
}
static const struct wl_callback_listener frames={frame_done};
static void configure(void *data,struct zwlr_layer_surface_v1 *layer,
                      uint32_t serial,uint32_t width,uint32_t height) {
    struct output *o=data;
    zwlr_layer_surface_v1_ack_configure(layer,serial);
    if(!width || !height || width>32768 || height>32768) exit(1);
    double scale=fmin(1.,sqrt(1920.*1080/(width*height)));
    int w=fmax(1,width*scale), h=fmax(1,height*scale);
    if(w!=o->w || h!=o->h) free_buffers(o);
    wp_viewport_set_destination(o->viewport,width,height);
    o->width=width;o->height=height;
    o->w=w; o->h=h; o->dirty=1;
}
static void closed(void *data,struct zwlr_layer_surface_v1 *layer) {
    (void)layer;
    struct output *o=data;
    if(focus==o) unfocus();
    free_buffers(o);
    if(o->frame) wl_callback_destroy(o->frame);
    if(o->layer) zwlr_layer_surface_v1_destroy(o->layer);
    if(o->viewport) wp_viewport_destroy(o->viewport);
    if(o->surface) wl_surface_destroy(o->surface);
    wl_output_destroy(o->out);
    *o=(struct output){0};
}
static const struct zwlr_layer_surface_v1_listener layers={configure,closed};
static void attach(struct output *o) {
    o->surface=wl_compositor_create_surface(compositor);
    o->viewport=wp_viewporter_get_viewport(porter,o->surface);
    o->layer=zwlr_layer_shell_v1_get_layer_surface(shell,o->surface,o->out,
                                                  ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND,"asciispace");
    zwlr_layer_surface_v1_add_listener(o->layer,&layers,o);
    zwlr_layer_surface_v1_set_anchor(o->layer,15);
    zwlr_layer_surface_v1_set_exclusive_zone(o->layer,-1);
    input_region(o);
    wl_surface_commit(o->surface);
}
static void add(void *data,struct wl_registry *reg,uint32_t id,const char *name,uint32_t version) {
    (void)data;(void)version;
#define BIND(key,target) if(!strcmp(name,#key)) {target=wl_registry_bind(reg,id,&key##_interface,1);return;}
    BIND(wl_compositor,compositor)
    BIND(wl_shm,shm)
    BIND(zwlr_layer_shell_v1,shell)
    BIND(wp_viewporter,porter)
    if(!strcmp(name,"wl_seat") && !seat){
        seat_id=id;
        seat=wl_registry_bind(reg,id,&wl_seat_interface,1);
        wl_seat_add_listener(seat,&seat_listener,NULL);
    }
    if(!strcmp(name,"wl_output")) for(unsigned i=0;i<16;i++) if(!outputs[i].out){
        outputs[i].id=id;
        outputs[i].out=wl_registry_bind(reg,id,&wl_output_interface,1);
        if(init) attach(&outputs[i]);
        break;
    }
}
static void removed(void *data,struct wl_registry *reg,uint32_t id) {
    (void)data;(void)reg;
    if(seat && id==seat_id){
        capabilities(NULL,seat,0);
        wl_seat_destroy(seat);seat=NULL;
    }
    for(int i=0;i<16;i++) if(outputs[i].id==id && outputs[i].out) closed(&outputs[i],NULL);
}
static const struct wl_registry_listener registry_listener={add,removed};

static double return_height(void) {
    FILE *f=fopen("return","r");
    if(!f) return 0;
    double height;
    int valid=fscanf(f,"%lf",&height)==1 && height>=0 && height<=.35;
    fclose(f);
    return valid ? height : 0;
}
static void resume_desktop(void) {
    double height=return_height();
    // The compositor may have withheld frame callbacks while locked. Submit
    // a fresh frame immediately, without reusing a busy buffer.
    for(int i=0;i<16;i++) if(outputs[i].out){
        struct output *o=&outputs[i];
        if(o->frame) wl_callback_destroy(o->frame);
        o->frame=NULL;
        o->return_start=0;
        o->return_height=height;
        o->dirty=1;
    }
}

static void damage_box(struct output *o,struct ham_box box){
    double sx=(double)o->width/o->w,sy=(double)o->height/o->h;
    wl_surface_damage(o->surface,floor(box.x*sx)-2,floor(box.y*sy)-2,
                      ceil(box.w*sx)+5,ceil(box.h*sy)+5);
}

static int update(struct output *o,double time,double start) {
    if(!o->w || o->frame || (!animated() && !o->dirty && !o->returning)) return -1;
    struct buffer *b=&o->buf[o->buf[0].busy?1:0];
    if(b->busy) return -1;
    if(!o->dirty && o->next>time) return (int)ceil((o->next-time)*1000);
    int fresh=!b->wl;
    if(fresh) allocate(b,o->w,o->h);
    if(!o->return_start) o->return_start=time;
    o->returning=set_slide(time-o->return_start,(int)round(o->h*o->return_height),0);
    if(o->dirty || o->returning){
        b->cache->valid=0;
        b->cache->hamster.w=0;
    }
    runner=&o->pet;
    wind_input=interactive() && is_nature(scene.shape) ? &o->wind : NULL;
    draw(b->pixels,o->w,o->h,time-start,o->returning ? NULL : b->cache);
    wind_input=NULL;
    if(fresh && b->offset) printf("backdrop %s\n",backdrop_path);
    wl_surface_attach(o->surface,b->wl,0,0);
    // Buffer age and the previous on-screen frame need not match.
    int partial=is_pet(scene.shape) && !o->returning;
    const struct patches *particles=&b->cache->patches;
    if(partial && !o->dirty && o->displayed.w){
        damage_box(o,o->displayed);
        damage_box(o,b->cache->hamster);
        for(int i=0;i<o->flake_count+particles->count;i++){
            struct patch r=i<o->flake_count?o->flakes[i]:particles->rects[i-o->flake_count];
            damage_box(o,(struct ham_box){r.pos%o->w,r.pos/o->w,r.width,r.height});
        }
    } else wl_surface_damage(o->surface,0,0,INT32_MAX,INT32_MAX);
    o->flake_count=partial?particles->count:0;
    if(o->flake_count) memcpy(o->flakes,particles->rects,o->flake_count*sizeof(*o->flakes));
    o->displayed=partial?b->cache->hamster:(struct ham_box){0};
    if(animated() || o->returning){
        o->frame=wl_surface_frame(o->surface);
        wl_callback_add_listener(o->frame,&frames,o);
    }
    wl_surface_commit(o->surface);
    commits++;
    // Keep an absolute deadline. Reset after a pause instead of catching up
    // on missed frames. The compositor must still signal frame_done.
    int fps=frame_rate();
    if(partial) fps=pet_fps(&o->pet);
    double period=1./(o->returning ? fmax(SLIDE_FPS,scene.fps) : fps);
    if(o->dirty || o->next+period<=time) o->next=time;
    o->next+=period;
    b->busy=1; o->dirty=0;
    return -1;
}
static int read_scene(double *start) {
    FILE *f=fopen("scene","r");
    if(!f) return 0;
    char line[256]={0};
    int was_interactive=interactive(),old_shape=scene.shape,old_size=scene.size;
    double time=now();
    int valid=fgets(line,sizeof(line),f)!=NULL && parse_at(line,time-*start);
    if(valid && fgets(line,sizeof(line),f)) parse_clock(line,time,start);
    fclose(f);
    for(int i=0;i<16;i++){
        struct output *o=&outputs[i];
        o->dirty=1;
        if(was_interactive!=interactive()) input_region(o);
        if(old_shape!=scene.shape || old_size!=scene.size || !interactive()) o->wind=(struct nature_wind){0};
        if(!is_pet(scene.shape)) o->pet=(struct hamster){0};
        for(int j=0;j<2;j++) if(o->buf[j].cache){
            o->buf[j].cache->valid=0;
            o->buf[j].cache->hamster.w=0;
        }
    }
    return valid;
}
static int watch_scene(const char *dir) {
    if(chdir(dir)) return -1;
    int watch=inotify_init1(IN_CLOEXEC|IN_NONBLOCK);
    if(watch<0 || inotify_add_watch(watch,".",IN_MOVED_TO|IN_CLOSE_WRITE|IN_DELETE)<0) return -1;
    return watch;
}
static int scene_changed(int watch,const char *file,int stats,int desktop,int *returned) {
    char events[8192] __attribute__((aligned(__alignof__(struct inotify_event))));
    ssize_t n=read(watch,events,sizeof(events));
    int changed=0;
    for(ssize_t p=0;p<n;){
        struct inotify_event *e=(struct inotify_event*)(events+p);
        if((e->len && !strcmp(e->name,file)) || (e->mask&IN_Q_OVERFLOW)) changed=1;
        if(desktop && (e->mask&IN_CLOSE_WRITE) && e->len && !strcmp(e->name,"return")){
            if(returned) *returned=1;
            else resume_desktop();
        }
        if(stats && e->len && !strcmp(e->name,"sample"))
            printf("commits %llu\n",commits);
        p+=sizeof(*e)+e->len;
    }
    return changed;
}

#include "stream.h"
#include "lock.h"
#include "desktop.h"

static int run(const char *dir) {
    int watch=watch_scene(dir);
    if(watch<0) return 1;
    double start=now();
    if(!read_scene(&start)) return 1;
    struct wl_display *d=wl_display_connect(NULL);
    if(!d) return 1;
    struct wl_registry *reg=wl_display_get_registry(d);
    wl_registry_add_listener(reg,&registry_listener,NULL);
    if(wl_display_roundtrip(d)<0 || !compositor || !shell || !shm || !porter) return 1;
    init=1;
    for(int i=0;i<16;i++) if(outputs[i].out) attach(&outputs[i]);
    struct pollfd pf[]={{wl_display_get_fd(d),POLLIN,0},{watch,POLLIN,0}};
    int stats=getenv("ASCIISPACE_STATS")!=NULL;
    for(;;){
        if(wl_display_dispatch_pending(d)<0) return 1;
        double time=now();
        int delay=-1, mapped=0;
        for(int i=0;i<16;i++) if(outputs[i].out){
            int ms=update(&outputs[i],time,start);
            if(ms>=0 && (delay<0 || ms<delay)) delay=ms;
            mapped+=outputs[i].next>0;
        }
        pf[0].events=POLLIN;
        if(wl_display_flush(d)<0){
            if(errno!=EAGAIN) return 1;
            pf[0].events|=POLLOUT;
        }
        if(!ready && mapped) {puts("ready");ready=1;}
        int result=poll(pf,2,delay);
        if(result<0 && errno==EINTR) continue;
        if(result<0 || pf[0].revents&(POLLHUP|POLLERR)) return 1;
        if((pf[1].revents&POLLIN) && scene_changed(watch,"scene",stats,1,NULL) && !read_scene(&start)) return 0;
        if((pf[0].revents&POLLIN) && wl_display_dispatch(d)<0) return 1;
    }
}

int main(int argc,char **argv) {
    if((argc==7 || argc==8) && !strcmp(argv[1],"--frame"))
        return desktop_frame(argv[2],argv[3],atoi(argv[4]),atoi(argv[5]),atof(argv[6]),argv[7]);
    setvbuf(stdout,NULL,_IOLBF,0);
    if(argc==5 && !strcmp(argv[1],"--wallpaper"))
        return wallpaper(argv[2],atoi(argv[3]),atoi(argv[4]));
    if(argc==2 && !strcmp(argv[1],"--clear-wallpaper")) return wallpaper(NULL,0,0);
    if((argc==6 || argc==7) && !strcmp(argv[1],"--lock"))
        return stream_frames(argv[2],atoi(argv[3]),atoi(argv[4]),atoi(argv[5]),0,argc==7,NULL);
    if(argc==6 && !strcmp(argv[1],"--layer")){
        atexit(remove_backdrop);
        return stream_frames(argv[2],atoi(argv[3]),atoi(argv[4]),0,atoi(argv[5]) ? 2 : 1,1,NULL);
    }
    if(argc==6 && !strcmp(argv[1],"--studio") && !strncmp(argv[5],"preview-",8) &&
       argv[5][8] && !argv[5][8+strspn(argv[5]+8,"0123456789")])
        return stream_frames(argv[2],atoi(argv[3]),atoi(argv[4]),0,0,1,argv[5]);
    if(argc==9 && !strcmp(argv[1],"--preview"))
        return preview(argv[2],argv[3],atoi(argv[4]),atoi(argv[5]),atoi(argv[6]),atof(argv[7]),atof(argv[8]));
    if(argc==2 && !strcmp(argv[1],"--check")){
        uint32_t *pixels=calloc(1920*1080,4);
        char invalid[64];
        snprintf(invalid,sizeof invalid,"%d 1 90 1 1 40 100 12 000000",SHAPE_COUNT);
        if(!pixels || parse(invalid)) return 1;
        if(!parse("0 1 90 1 1 40 100 120 000000") ||
            parse("0 1 90 1 1 40 100 121 000000")) return 1;
        double start=now();
        scene.motion=1;
        int frames=0;
        for(int shape=0;shape<SHAPE_COUNT;shape++){
            if(shape==6 || !supported_shape(shape)) continue;
            scene.shape=shape;
            for(int i=0;i<20;i++){
                draw(pixels,1920,1080,i/12.,NULL);
                frames++;
            }
        }
        printf("1080p: %.2f ms/frame\n",(now()-start)*1000/frames);
        // An incremental frame must be identical to a full redraw.
        struct frame_cache cache={0};
        scene.shape=0;
        scene.motion=scene.shimmer=0;
        scene.snow=240;
        uint32_t *full=calloc(1920*1080,4);
        if(!full) return 1;
        for(int i=0;i<40;i++){
            draw(pixels,1920,1080,i*.7,&cache);
            draw(full,1920,1080,i*.7,NULL);
            if(memcmp(pixels,full,1920*1080*4)) return 1;
        }
        free(full);
        free(pixels);
        return 0;
    }
    if(argc!=2) return 2;
    atexit(remove_backdrop);
    int code=run(argv[1]);
    puts("stopped");
    return code;
}
