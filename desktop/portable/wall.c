#include "input.h"

enum field { SHAPE, COAT, SCALE, SPEED, TRACKS, INTERACT, PAUSE };
struct option {
    const char *group, *name;
    enum field field;
    int value;
    const char *preset;
};
static const struct option options[] = {
#include "wall-catalog.h"
    {"Size","50%",SCALE,50,NULL},
    {"Size","75%",SCALE,75,NULL},
    {"Size","100%",SCALE,100,NULL},
    {"Size","125%",SCALE,125,NULL},
    {"Size","150%",SCALE,150,NULL},
    {"Speed","50%",SPEED,50,NULL},
    {"Speed","75%",SPEED,75,NULL},
    {"Speed","100%",SPEED,100,NULL},
    {"Speed","150%",SPEED,150,NULL},
    {"Speed","200%",SPEED,200,NULL},
    {NULL,"Paw prints",TRACKS,0,NULL},
    {NULL,"Mouse interaction",INTERACT,0,NULL},
    {NULL,"Pause",PAUSE,0,NULL},
};

int wall_items(void) { return sizeof options / sizeof *options; }

WallSettings wall_defaults(void) {
    return (WallSettings){.shape=HAMSTER,.scale=100,.speed=100,.tracks=1,.interact=1,.fps=30};
}

double wall_time(void) { return now(); }

static struct scene selected;
int wall_set_scene(WallSettings *s,const char *encoded,WallPhoto photo) {
    if(!load_model(encoded,photo)) return 0;
    selected=scene;
    s->shape=scene.shape;
    s->fps=scene.fps;
    s->scale=scene.size;
    s->speed=scene.motion_speed;
    s->tracks=scene.tracks;
    s->interact=scene.interact;
    if(!++s->revision) s->revision=1;
    return 1;
}

static int *setting(WallSettings *s,enum field field) {
    switch(field){
        case SHAPE: return &s->shape;
        case COAT: return &s->coat;
        case SCALE: return &s->scale;
        case SPEED: return &s->speed;
        case TRACKS: return &s->tracks;
        case INTERACT: return &s->interact;
        case PAUSE: return &s->pause;
    }
    abort();
}

static const struct option *find_option(enum field field,int value) {
    for(int i=0;i<wall_items();i++)
        if(options[i].field==field && options[i].value==value) return options+i;
    return NULL;
}

void wall_validate(WallSettings *s) {
    WallSettings defaults=wall_defaults();
    for(enum field key=SHAPE;key<=PAUSE;key++){
        int *value=setting(s,key);
        int valid=key>=TRACKS ? (unsigned)*value<2 : find_option(key,*value)!=NULL;
        if(!valid) *value=*setting(&defaults,key);
    }
}

int wall_nature(const WallSettings *s) { return is_nature(s->shape); }

int wall_interactive(const WallSettings *s) {
    return (is_pet(s->shape) || wall_nature(s)) && s->interact && !s->pause && (!s->revision || selected.motion);
}

WallItem wall_item(const WallSettings *s,int i) {
    if((unsigned)i>=(unsigned)wall_items()) return (WallItem){0};
    const struct option *opt=options+i;
    int enabled=1;
    if(opt->field==COAT) enabled=s->shape==HAMSTER;
    if(opt->field==TRACKS) enabled=is_pet(s->shape);
    if(opt->field==INTERACT) enabled=is_pet(s->shape) || wall_nature(s);
    WallSettings copy=*s;
    int current=*setting(&copy,opt->field);
    return (WallItem){opt->group,opt->name,opt->group ? current==opt->value : current,enabled};
}

void wall_select(WallSettings *s,int i) {
    if(!wall_item(s,i).enabled) return;
    const struct option *opt=options+i;
    int *value=setting(s,opt->field);
    *value=opt->group ? opt->value : !*value;
}

// Only the current draw borrows the renderer's global scene and runner.
// Each monitor owns its pixels, patch history, animal and animation clock.
struct Wall {
    int w,h,ready;
    double last,elapsed,next;
    WallSettings settings;
    struct scene model;
    struct hamster pet;
    struct nature_wind wind;
    struct frame_cache cache;
    uint32_t pixels[];
};

Wall *wall_create(int width,int height) {
    if(width<1 || height<1 || width>32768 || height>32768) return NULL;
    double factor=fmin(1,sqrt(1920.*1080/(width*height)));
    int w=fmax(1,width*factor),h=fmax(1,height*factor);
    Wall *wall=calloc(1,sizeof *wall+w*h*sizeof(uint32_t));
    if(wall){ wall->w=w; wall->h=h; }
    return wall;
}

void wall_free(Wall *wall) { free(wall); }
int wall_width(const Wall *wall) { return wall->w; }
int wall_height(const Wall *wall) { return wall->h; }
const uint32_t *wall_pixels(const Wall *wall) { return wall->pixels; }

void wall_leave(Wall *wall) {
    if(wall){ham_release(&wall->pet);wind_leave(&wall->wind);}
}

void wall_pointer(Wall *wall,double x,double y,int left,int right) {
    if(!wall->ready || !wall_interactive(&wall->settings) ||
       !(x>=0 && x<=1 && y>=0 && y<=1) || (left && right)){
        wall_leave(wall);
        return;
    }
    struct hamster *p=&wall->pet;
    scene=wall->model;
    double time=now();
    if(is_nature(scene.shape)){
        wind_pointer(&wall->wind,wall->w,wall->h,x*wall->w,y*wall->h,time);
        return;
    }
    if((p->left && !left) || (p->right && !right)) ham_release(p);
    ham_pointer(p,x*wall->w,y*wall->h,time);
    if((left && !p->left) || (right && !p->right)) ham_button(p,right,1,time);
}

static int configure(Wall *wall,WallSettings s) {
    if(s.revision) scene=selected;
    else {
        wall_validate(&s);
        const struct option *opt=s.shape==HAMSTER ? find_option(COAT,s.coat) : find_option(SHAPE,s.shape);
        if(!opt || !load_model(opt->preset,(WallPhoto){0})) return 0;
        scene.size=fmin(200,scene.size*s.scale/100);
        scene.motion_speed=fmin(200,scene.motion_speed*s.speed/100);
        scene.tracks=s.tracks;
        scene.interact=s.interact;
    }
    if(wall->settings.shape!=s.shape){
        wall->elapsed=0;
        wall->pet=(struct hamster){0};
    } else {
        scene.motion_offset=wall->model.motion_offset+
            wall->elapsed*(wall->model.motion_speed-scene.motion_speed)*.01;
        scene.snow_offset=wall->model.snow_offset+wall->elapsed*(wall->model.speed-scene.speed)*.01;
    }
    if(!wall_interactive(&s)) wall_leave(wall);
    if(!wall_interactive(&s) || wall->model.shape!=scene.shape || wall->model.size!=scene.size)
        wall->wind=(struct nature_wind){0};
    wall->cache.valid=0;
    wall->cache.hamster.w=0;
    wall->cache.patches.count=wall->cache.patches.used=0;
    wall->settings=s;
    wall->model=scene;
    wall->ready=1;
    return 1;
}

static int step(Wall *wall,const WallSettings *settings,double time) {
    WallSettings old=wall->settings;
    int changed=!wall->ready || old.revision!=settings->revision || old.shape!=settings->shape || old.coat!=settings->coat ||
        old.scale!=settings->scale || old.speed!=settings->speed || old.tracks!=settings->tracks ||
        old.interact!=settings->interact || old.pause!=settings->pause;
    if(!changed && (old.pause || time<wall->next)) return 0;
    if(wall->ready && !old.pause) wall->elapsed+=fmin(.25,fmax(0,time-wall->last));
    wall->last=time;
    if(changed && !configure(wall,*settings)) return 0;
    scene=wall->model;
    runner=&wall->pet;
    wind_input=wall_nature(settings) && wall_interactive(settings) ? &wall->wind : NULL;
    draw(wall->pixels,wall->w,wall->h,wall->elapsed,&wall->cache);
    int fps=is_pet(scene.shape) ? pet_fps(runner) : frame_rate();
    wind_input=NULL;
    runner=&local_hamster;
    // Keep the cadence even when timer and render frequencies differ.
    if(changed || time-wall->next>.1) wall->next=time;
    wall->next=animated() ? wall->next+1./fps : INFINITY;
    return 1;
}

int wall_draw(Wall *wall,const WallSettings *settings) {
    return step(wall,settings,now());
}
