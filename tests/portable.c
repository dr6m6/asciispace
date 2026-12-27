#include <assert.h>
#include "../desktop/portable/wall.c"

static int index_of(const char *label) {
    for(int i=0;i<wall_items();i++) if(!strcmp(options[i].name,label)) return i;
    abort();
}

static int foreground(Wall *wall) {
    int count=0;
    const uint32_t *p=wall_pixels(wall);
    for(int i=0;i<wall_width(wall)*wall_height(wall);i++)
        if(p[i]!=wall->model.background) count++;
    return count;
}

static void catalog(void) {
    WallSettings s=wall_defaults();
    assert(s.shape==HAMSTER && wall_interactive(&s) && s.tracks);
    Wall *w=wall_create(640,360);
    assert(w);
    int seen[SHAPE_COUNT]={0},count=0;
    for(int i=0;i<wall_items();i++){
        if(options[i].field!=SHAPE) continue;
        wall_select(&s,i);
        assert(wall_item(&s,i).checked && !seen[s.shape]++);
        assert(wall_item(&s,index_of("Paw prints")).enabled==is_pet(s.shape));
        assert(wall_item(&s,index_of("Winter")).enabled==(s.shape==HAMSTER));
        assert(step(w,&s,i+1) && w->model.shape==s.shape);
        assert(foreground(w)>0);
        assert(step(w,&s,i+1.2));
        count++;
    }
    assert(count==43);
    assert(!wall_item(&s,-1).enabled && !wall_item(&s,wall_items()).enabled);
    wall_select(&s,index_of("Winter"));
    assert(s.coat==0);
    s=(WallSettings){.shape=6,.scale=-1,.speed=0,.tracks=3,.coat=5,.pause=42,.interact=-1};
    wall_validate(&s);
    assert(s.shape==HAMSTER && s.scale==100 && s.speed==100 && !s.pause &&
           s.coat==0 && s.tracks && wall_interactive(&s));
    wall_free(w);
}

static void hamster(void) {
    WallSettings s=wall_defaults();
    Wall *a=wall_create(800,450),*b=wall_create(450,800);
    assert(a && b && step(a,&s,0) && step(b,&s,0));
    assert(wall_pixels(a)!=wall_pixels(b) && a->pet.w==800 && b->pet.w==450);
    uint32_t *first=malloc(800*450*4);
    assert(first);
    memcpy(first,wall_pixels(a),800*450*4);
    assert(!step(a,&s,.001));
    for(int i=1;i<=30;i++) step(a,&s,i*.05);
    assert(memcmp(first,wall_pixels(a),800*450*4));
    assert(a->cache.patches.count && !b->cache.patches.count);
    wall_select(&s,index_of("Paw prints"));
    assert(step(a,&s,1.51) && !a->cache.patches.count);
    wall_select(&s,index_of("Winter"));
    assert(step(a,&s,1.52) && a->model.colors[0][2]==255);
    wall_select(&s,index_of("Smoky"));
    assert(step(a,&s,1.53) && a->model.colors[0][2]==0xd7);

    // Independent gesture state on two outputs, with a different aspect ratio.
    wall_pointer(a,.75,.30,0,1);
    a->pet.pressed-=1;
    assert(step(a,&s,1.75) && a->pet.following && !b->pet.following);
    wall_leave(a);
    assert(!a->pet.following && !a->pet.right);
    double x=a->pet.x/a->w,y=a->pet.y/a->h;
    wall_pointer(a,x,y,1,0);
    wall_pointer(a,x+.02,y,1,0);
    assert(a->pet.left && a->pet.last_stroke>0);
    wall_select(&s,index_of("Mouse interaction"));
    assert(step(a,&s,1.76) && !a->pet.left);
    wall_pointer(a,x,y,0,1);
    assert(!a->pet.right);
    wall_select(&s,index_of("Pause"));
    assert(step(a,&s,2) && !wall_interactive(&s));
    memcpy(first,wall_pixels(a),800*450*4);
    assert(!step(a,&s,800) && !memcmp(first,wall_pixels(a),800*450*4));
    double elapsed=a->elapsed;
    wall_select(&s,index_of("Pause"));
    assert(step(a,&s,801) && a->elapsed==elapsed);
    s.speed=200;
    assert(step(a,&s,801.04));
    assert(fabs(a->pet.last-(elapsed+.04))<.0001);
    assert(step(a,&s,801.24));
    assert(fabs(a->pet.last-(elapsed+.44))<.0001);
    s.scale=150;
    assert(step(a,&s,801.25) && a->model.size==150);
    free(first);
    wall_free(a);wall_free(b);
}

static void nature(void) {
    WallSettings s=wall_defaults();
    wall_select(&s,index_of("Willow"));
    assert(wall_nature(&s) && wall_interactive(&s));
    Wall *a=wall_create(800,450),*b=wall_create(800,450);
    assert(a && b && step(a,&s,0) && step(b,&s,0));
    wall_pointer(a,.35,.3,0,0);
    wall_pointer(a,.55,.3,0,0);
    assert(a->wind.travel>0 && !b->wind.travel);
    assert(step(a,&s,.05) && step(b,&s,.05));
    assert(memcmp(a->pixels,b->pixels,800*450*4));
    wall_select(&s,index_of("Mouse interaction"));
    assert(!wall_interactive(&s));
    assert(step(a,&s,.1) && step(b,&s,.1));
    wall_pointer(a,.45,.4,0,0);
    assert(!a->wind.used && !a->wind.tracking && !memcmp(a->pixels,b->pixels,800*450*4));
    assert(step(a,&s,.4) && memcmp(a->pixels,b->pixels,800*450*4));
    wall_free(a);wall_free(b);
}

int main(void) {
    assert(!wall_create(-1,720) && !wall_create(800,0) && !wall_create(65536,1));
    Wall *w=wall_create(3840,2160);
    WallSettings s=wall_defaults();
    assert(w && wall_width(w)==1920 && wall_height(w)==1080 && wall_draw(w,&s));
    wall_free(w);
    catalog();
    hamster();
    nature();
    puts("ok: 43 native menu scenes, coats, tracks, gestures, pause, independent displays");
}
