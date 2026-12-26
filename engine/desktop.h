// The standalone studio reads one BMP from stdout per request. GNOME and
// Plasma read the same format from the user's ephemeral runtime directory.
#include <sys/file.h>
#include <sys/stat.h>

static int write_bmp(FILE *out,uint32_t *pixels,int w,int h) {
    const size_t bytes=(size_t)w*h*4;
    uint32_t header[]={54+bytes,0,54,40,w,-h,0x200001,0,bytes,0,0,0,0};
    for(int i=0;i<w*h;i++) pixels[i]|=0xff000000;
    return fwrite("BM",1,2,out)==2 && fwrite(header,sizeof header,1,out)==1 &&
        fwrite(pixels,1,bytes,out)==bytes;
}

static int desktop_frame(const char *dir,const char *settings,int width,int crop,double time,const char *stamp) {
    if((width!=800 && width!=1920 && width!=3840) || chdir(dir) || !parse(settings) ||
       !isfinite(time) || time<0 || time>1e8) return 1;
    time_t utc=0;
    if(stamp){
        if(scene.shape!=JUPITER || !*stamp || stamp[strspn(stamp,"0123456789")]) return 1;
        long long seconds=strtoll(stamp,NULL,10);
        if(seconds<0 || seconds>253402300799LL || (time_t)seconds!=seconds) return 1;
        utc=(time_t)seconds;
    }
    int w=width==800 ? 1920 : width,h=w*9/16;
    uint32_t *pixels=malloc((size_t)w*h*4);
    if(!pixels) return 1;
    if(stamp) draw_at(pixels,w,h,time,NULL,utc);
    else draw(pixels,w,h,time,NULL);
    if(width==800){
        uint32_t *small=malloc(800*450*4);
        if(!small){free(pixels);return 1;}
        thumbnail(pixels,w,h,crop,small,800,450,800);
        free(pixels);
        pixels=small;
    }
    int ok=write_bmp(stdout,pixels,width,width*9/16) && !fflush(stdout);
    free(pixels);
    return !ok;
}

static int frame_dir=-1;
static void remove_frame(void) {
    unlinkat(frame_dir,"next.bmp",0);
    unlinkat(frame_dir,"frame.bmp",0);
}
static void terminate_wallpaper(int sig) {
    remove_frame();
    _exit(128+sig);
}
static int publish_frame(uint32_t *pixels,int w,int h) {
    int fd=openat(frame_dir,"next.bmp",O_CREAT|O_TRUNC|O_NOFOLLOW|O_WRONLY|O_CLOEXEC,0600);
    if(fd<0) return 0;
    FILE *f=fdopen(fd,"wb");
    if(!f){close(fd);return 0;}
    int ok=write_bmp(f,pixels,w,h);
    return !fclose(f) && ok && !renameat(frame_dir,"next.bmp",frame_dir,"frame.bmp");
}

static int wallpaper(const char *dir,int w,int h) {
    const char *runtime=getenv("XDG_RUNTIME_DIR");
    if(!runtime || runtime[0]!='/') return 1;
    int base=open(runtime,O_DIRECTORY|O_RDONLY|O_CLOEXEC);
    if(base<0 || (mkdirat(base,"asciispace",0700) && errno!=EEXIST)) return 1;
    frame_dir=openat(base,"asciispace",O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    close(base);
    struct stat st;
    if(frame_dir<0 || fstat(frame_dir,&st) || st.st_uid!=geteuid() || (st.st_mode&077) ||
       flock(frame_dir,LOCK_EX|LOCK_NB)) return 1;
    atexit(remove_frame);
    // Explicit off after a crash. Holding the same lock prevents removal
    // of a frame belonging to another running session.
    if(!dir) return 0;
    if(w<1 || h<1 || w>8192 || h>8192) return 1;
    int watch=watch_scene(dir);
    if(watch<0) return 1;
    signal(SIGTERM,terminate_wallpaper);
    signal(SIGINT,terminate_wallpaper);
    double scale=fmin(1.,sqrt(1920.*1080/(w*h)));
    w=fmax(1,w*scale);h=fmax(1,h*scale);
    uint32_t *pixels=malloc((size_t)w*h*4);
    if(!pixels) return 1;
    double start=now(),next=start;
    struct pollfd event={watch,POLLIN,0};
    int changed=1;
    for(;;){
        if(changed){
            if(!read_scene(&start)) return ready ? 0 : 1;
            changed=0;
            next=now();
        }
        double t=now();
        if(t>=next){
            draw(pixels,w,h,fmax(0,t-start),NULL);
            if(!publish_frame(pixels,w,h)) return 1;
            if(!ready){puts("ready");ready=1;}
            next=animated() ? t+1./fmin(20,frame_rate()) : INFINITY;
        }
        int delay=isfinite(next) ? fmax(0,ceil((next-now())*1000)) : -1;
        int result=poll(&event,1,delay);
        if(result<0 && errno==EINTR) continue;
        if(result<0 || event.revents&(POLLERR|POLLNVAL|POLLHUP)) return 1;
        if(event.revents&POLLIN) changed=scene_changed(watch,"scene",0,0,NULL);
    }
}
