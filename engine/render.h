#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// Legacy memory model macros collide with the depth variables in abyss.
#undef near
#undef far
#endif
#include "assets.h"
// IDs are persisted by the plugin. Never renumber surviving scenes.
enum { LUNA=7, SATURN, JELLY, BLOOM, TIDE=12, ABYSS, ECLIPSE=15, GALAXY,
       AURORA=20, SAKURA, MANTA, EYE, PEAKS, JUPITER,
       WHIRLPOOL, NURSERY, COMET, BINARY, HELIX, SOMBRERO, PULSAR, SUN, KOI, HAMSTER, CAT, DOG, FOX, PENGUIN, WHALE_SHARK, CLOWNFISH, BLUE_TANG, LIONFISH,
       WILLOW, DANDELION, POPPIES, SPRUCE_FOREST, WHEAT, LIGHTHOUSE, PAGODA, CITY, SHAPE_COUNT };
static int is_pet(int shape){return shape>=HAMSTER && shape<=PENGUIN;}
static int is_nature(int shape){return shape>=WILLOW && shape<=WHEAT;}
static int is_architecture(int shape){return shape>=LIGHTHOUSE && shape<=CITY;}
static int is_reef(int shape){return shape==MANTA || (shape>=WHALE_SHARK && shape<=LIONFISH);}
static int supported_shape(int shape) {
    return (unsigned)shape<SHAPE_COUNT && shape!=11 && shape!=14 && !(shape>=17 && shape<=19);
}

// Bit 0 is reserved for old camera values. Both now use the wide view.
enum { TWINKLE=2, DRIFT=4, MAX_STARS=600, MAX_FLAKES=240 };
enum { SLIDE_FPS=60, BLUR_RADIUS=9 };
static const double slide_duration=.70;

enum { IMAGE_FIT=1, IMAGE_CROP, IMAGE_STRETCH };
struct scene {
    int shape, palette, size, season, shimmer, snow, speed, fps;
    int lift;
    int blur[2*BLUR_RADIUS+1],radius;
    unsigned background;
    double motion_offset,snow_offset;
    int tracks,interact,moons,stars,custom_sky,sky_flags,orbit_rate;
    double orbit_at,orbit_utc;
    double controls[3],color_wave,gust_at;
    int planet_count,shoal,route,fireflies;
    int day_cycle,minutes,birds;
    unsigned char moon_color[3],star_color[3];
    int detail,glow_level,invert,motion,motion_speed;
    int framing,align_x,align_y,original_colors;
    unsigned char snow_color[3];
    unsigned char colors[2][3];
};
static struct scene scene;
static int load_picture(void);

static int parse_scene(const char *s,double t,int memory_image) {
    struct scene a={.gust_at=-10,.day_cycle=1,.minutes=1215,.birds=18,.detail=3,.glow_level=100,.moons=1,.stars=220,.controls={1,1,1},.planet_count=4,.route=100,
                    .framing=IMAGE_FIT,.align_x=50,.align_y=50};
    int first,mode,x,y,wave,image_tail;
    double second,third;
    unsigned ink,glow,moon,star,snow=0xf4f7ff;
    int n=sscanf(s,"%d %d %d %d %d %d %d %d %6x %d %6x %6x %6x %d %d %d %d %d %d %d %n%6x %6x %d %lf %lf %d",&a.shape,&a.palette,&a.size,
               &a.season,&a.shimmer,&a.snow,&a.speed,&a.fps,&a.background,&a.detail,&ink,&glow,&snow,&a.glow_level,
               &a.invert,&a.motion,&a.motion_speed,&mode,&x,&y,&image_tail,&moon,&star,
               &first,&second,&third,&wave);
    if((n==19 || (n==20 && (unsigned)y<=1)) && is_pet(a.shape) && (unsigned)mode<=1 && (unsigned)x<=0xffffff){
        a.tracks=n==19 || y; a.interact=mode;a.stars=0;a.custom_sky=1;
        a.moon_color[0]=x>>16;a.moon_color[1]=x>>8;a.moon_color[2]=x;
        n=17;
    }
    // A one-shot studio gust belongs to a preview frame, never to a preset.
    if(n==25 && is_nature(a.shape) && (third==-1 || (third>=0 && third<=2e8))){
        a.gust_at=third;
        n=24;
    }
    if(n==24 && is_nature(a.shape) && (unsigned)mode<=1 && (unsigned)x<=100 &&
       (unsigned)y<=MAX_STARS && first>=25 && first<=150 && second>=20 && second<=165 && floor(second)==second){
        a.interact=mode;a.fireflies=y;a.custom_sky=1;
        a.controls[0]=x*.01;a.controls[1]=first*.01;a.controls[2]=second*.01;
        for(int c=0;c<3;c++){
            a.moon_color[c]=moon>>(16-8*c);
            a.star_color[c]=star>>(16-8*c);
        }
        n=17;
    }
    if(n==24 && is_architecture(a.shape) && (unsigned)mode<=1 && (unsigned)x<1440 &&
       (unsigned)y<=36 && first>=40 && first<=125 && second>=20 && second<=165 && floor(second)==second){
        a.day_cycle=mode;a.minutes=x;a.birds=y;a.custom_sky=1;
        a.controls[1]=first*.01;a.controls[2]=second*.01;
        for(int c=0;c<3;c++){
            a.moon_color[c]=moon>>(16-8*c);
            a.star_color[c]=star>>(16-8*c);
        }
        n=17;
    }
    if(n==25 && is_reef(a.shape) && (unsigned)mode<=48 && x>=25 && x<=125 &&
       (unsigned)y<=MAX_STARS && (unsigned)first<=200 && second>=0 && second<=200 && third>=0 && third<=200){
        a.shoal=mode;a.route=x;a.stars=y;a.custom_sky=1;
        a.controls[0]=first*.01;a.controls[1]=second*.01;a.controls[2]=third*.01;
        for(int c=0;c<3;c++){
            a.moon_color[c]=moon>>(16-8*c);
            a.star_color[c]=star>>(16-8*c);
        }
        n=17;
    }
    if(n==26 && a.shape>=WHIRLPOOL && a.shape<=SUN && (unsigned)wave<=100){
        a.color_wave=wave*.01;
        n=25;
    }
    if(n==25 && a.shape==JUPITER && first>1 && first<=3600 &&
       second>=0 && second<1e10 && third>=0 && third<1e14){
        a.orbit_rate=first; a.orbit_at=second; a.orbit_utc=third;
        n=22;
    } else if(n==25 && a.shape>=WHIRLPOOL && a.shape<=KOI && (unsigned)first<=200 &&
              second>=0 && second<=200 && third>=0 && third<=200){
        if(a.shape==NURSERY){
            if(first<1 || first>4) return 0;
            a.planet_count=first;
        }
        a.controls[0]=first*.01; a.controls[1]=second*.01; a.controls[2]=third*.01;
        n=22;
    }
    // Fields after motion speed belong to the selected scene type.
    if((n==20 || n==21) && a.shape==6 && mode>=IMAGE_FIT && mode<=IMAGE_STRETCH &&
       (unsigned)x<=100 && (unsigned)y<=100){
        // The optional flag shares a position with a hex color for space scenes.
        const char *flag=s+image_tail;
        if(*flag){
            if((*flag!='0' && *flag!='1') || flag[1+strspn(flag+1," \t\r\n")]) return 0;
            a.original_colors=*flag=='1';
        }
        a.framing=mode; a.align_x=x; a.align_y=y;
        n=17;
    }
    if(n==22 && a.shape>=JUPITER && a.shape<=KOI && (unsigned)mode<=7 && (unsigned)x<=1 &&
       (unsigned)y<=MAX_STARS){
        a.sky_flags=mode; a.moons=x; a.stars=y;
        a.custom_sky=1;
        for(int c=0;c<3;c++){
            a.moon_color[c]=moon>>(16-8*c);
            a.star_color[c]=star>>(16-8*c);
        }
        n=17;
    }
    if(is_pet(a.shape) || is_nature(a.shape) || is_architecture(a.shape) || (is_reef(a.shape) && !a.custom_sky)) a.stars=0;
    if(n<17) a.motion_speed=a.speed;
    if ((n!=9 && n!=12 && n!=14 && n!=17) || (unsigned)a.glow_level>200 || a.detail<1 || a.detail>4 ||
        (unsigned)a.invert>1 || (unsigned)a.motion>1 || a.motion_speed<1 || a.motion_speed>200 ||
        !supported_shape(a.shape) ||
        (unsigned)a.palette>=sizeof(palettes)/sizeof(*palettes) ||
        a.size<25 || a.size>200 || (unsigned)a.season>4 || (unsigned)a.shimmer>1 ||
        (unsigned)a.snow>MAX_FLAKES || a.speed<1 || a.speed>200 || a.fps<4 || a.fps>120)
        return 0;
    if(a.shape==6 && !memory_image && !load_picture()) return 0;
    memcpy(a.colors,palettes[a.palette],sizeof(a.colors));
    for(int c=0;c<3;c++) a.snow_color[c]=snow>>(16-8*c);
    if(n>=12) for(int c=0;c<3;c++){
        a.colors[0][c]=ink>>(16-8*c);
        a.colors[1][c]=glow>>(16-8*c);
    }
    // A speed edit affects future movement only. Keep both clocks continuous.
    if(scene.speed){
        a.motion_offset=scene.motion_offset+t*(scene.motion_speed-a.motion_speed)*.01;
        a.snow_offset=scene.snow_offset+t*(scene.speed-a.speed)*.01;
    }
    scene=a;
    return 1;
}

// Luau os.clock() and both renderers use CLOCK_MONOTONIC on Linux.
// A second, optional line carries the phases at the last scene edit.
static inline int parse_clock(const char *line,double time,double *start) {
    double at,motion,snow;
    if(sscanf(line,"clock %lf %lf %lf",&at,&motion,&snow)!=3 ||
       !(at>=0 && at<=time && motion>=0 && motion<=2*at && snow>=0 && snow<=2*at)) return 0;
    *start=at;
    scene.motion_offset=motion;
    scene.snow_offset=snow;
    return 1;
}

// Cubic Hermite segments. The shared tangents carry velocity through
// the interior keys, leaving a longer, softer approach to the last pose.
static inline double slide(double seconds) {
    static const struct { double time,position,speed; } key[]={
        {0,0,0}, {.14,.10,2.11}, {.28,.54,3.13}, {.46,.90,1.09}, {slide_duration,1,0}
    };
    if(seconds<=0) return 0;
    if(seconds>=slide_duration) return 1;
    int i=0;
    while(seconds>key[i+1].time) i++;
    double dt=key[i+1].time-key[i].time;
    double t=(seconds-key[i].time)/dt,u=1-t;
    return key[i].position+ t*t*(1+2*u)*(key[i+1].position-key[i].position)
           +dt*t*u*(u*key[i].speed-t*key[i+1].speed);
}

// Sample a centered 10 ms exposure along the actual path. A quarter
// of the weight stays at the current pose to preserve the ASCII texture.
static inline int set_slide(double seconds,int from,int to) {
    scene.radius=0;
    if(from==to || seconds>=slide_duration){scene.lift=to;return 0;}
    double distance=to-from;
    scene.lift=from+(int)round(distance*slide(seconds));
    if(seconds<=0) return 1;
    memset(scene.blur,0,sizeof scene.blur);
    for(int i=0;i<32;i++){
        double sample=seconds+(i<24 ? (i-11.5)*.010/24 : 0);
        double shift=from+distance*slide(sample)-scene.lift;
        shift=fmin(BLUR_RADIUS,fmax(-BLUR_RADIUS,shift));
        int row=(int)floor(shift),fraction=(int)round((shift-row)*8);
        scene.blur[BLUR_RADIUS+row]+=8-fraction;
        if(fraction) scene.blur[BLUR_RADIUS+row+1]+=fraction;
        int radius=(int)ceil(fabs(shift));
        if(radius>scene.radius) scene.radius=radius;
    }
    return 1;
}

static int parse_at(const char *s,double t) { return parse_scene(s,t,0); }
static int parse(const char *s) { return parse_at(s,0); }

static uint32_t hash(uint32_t x) {
    x ^= x>>16; x*=0x7feb352dU; x^=x>>15; x*=0x846ca68bU;
    return x^(x>>16);
}
static double unit(uint32_t x) { return hash(x)/4294967296.; }
static int byte(int n) { return n<0?0:n>255?255:n; }
static uint32_t rgb(int r,int g,int b) {
    return (byte(r)<<16)|(byte(g)<<8)|byte(b);
}
#include "picture.h"
#include "motion.h"
#include "scenery.h"

static int moving_backdrop(void) {
    return scene.shimmer || (scene.shape!=6 && scene.shape!=JUPITER && scene.motion);
}
static int moving_stars(void) {
    return scene.shape>=JUPITER && scene.shape<=KOI && scene.stars && (scene.sky_flags&(TWINKLE|DRIFT));
}
static int animated(void) { return moving_backdrop() || scene.snow || scene.shape==JUPITER || moving_stars(); }
// Slow orbits need fewer redraws. Stars and snow can reuse a pose between ticks.
static inline int orbit_fps(void) {
    int fps=1+scene.orbit_rate/20;
    return fps<30 ? fps : 30;
}
static inline int frame_rate(void) {
    if(is_pet(scene.shape)) return scene.fps>30 ? 30 : scene.fps;
    if((scene.shape>=WHIRLPOOL || scene.shape==MANTA) && moving_backdrop()) return scene.fps>24 ? 24 : scene.fps;
    if(scene.shape<JUPITER || moving_backdrop() || scene.snow) return scene.fps;
    int fps=orbit_fps();
    if(moving_stars()){
        int stars=(scene.sky_flags&DRIFT) ? 30 : 12;
        if(fps<stars) fps=stars;
    }
    return fps<scene.fps ? fps : scene.fps;
}

static void glyph(uint32_t *dst,int w,int h,int x,int y,int size,unsigned ch,uint32_t color) {
    if (x<0 || y<0 || x+5*size>w || y+7*size>h) return;
    for(int j=0;j<7;j++){
        unsigned bits=font[ch][j];
        for(int i=0;i<5;i++) if(bits & (16>>i)){
            for(int b=0;b<size;b++) for(int a=0;a<size;a++)
                dst[(y+j*size+b)*w+x+i*size+a]=color;
        }
    }
}

// One patch per visible star or flake. Include the extra row and column
// for subpixel motion. Restore in reverse order to handle overlap.
struct patch { int pos,width,height; };
struct patches {
    int count,used;
    struct patch rects[MAX_STARS+MAX_FLAKES];
    uint32_t pixels[MAX_STARS*6*8+MAX_FLAKES*21*21];
};
static void save_patch(struct patches *p,const uint32_t *dst,int w,int pos,int width,int height) {
    if(!p) return;
    p->rects[p->count++]=(struct patch){pos,width,height};
    for(int j=0;j<height;j++){
        memcpy(p->pixels+p->used,dst+pos+j*w,width*sizeof(*dst));
        p->used+=width;
    }
}
static void restore_patches(struct patches *p,uint32_t *dst,int w) {
    while(p->count){
        struct patch r=p->rects[--p->count];
        p->used-=r.width*r.height;
        for(int j=0;j<r.height;j++)
            memcpy(dst+r.pos+j*w,p->pixels+p->used+j*r.width,r.width*sizeof(*dst));
    }
}

#include "jupiter.h"
#include "seasons.h"
#include "space.h"
static inline double now(void);
#include "hamster.h"
#include "reef.h"

// Filter only the figure and glow, before drawing snow. Copy one column
// at a time so subsequent samples never read already blurred pixels.
static void blur_figure(uint32_t *dst,int w,int h,int left,int top,int right,int bottom) {
    int r=scene.radius;
    top=fmax(0,top-r);
    bottom=fmin(h,bottom+r);
    uint32_t column[bottom-top+2*r];
    for(int x=left;x<right;x++){
        for(int i=0;i<r;i++) column[i]=column[bottom-top+r+i]=scene.background;
        for(int y=top;y<bottom;y++) column[y-top+r]=dst[y*w+x];
        for(int y=top;y<bottom;y++){
            // Separate red and blue by one byte. All weights sum to 256.
            unsigned rb=0x800080,g=0x8000;
            for(int i=-r;i<=r;i++){
                unsigned pixel=column[y-top+r+i],weight=scene.blur[BLUR_RADIUS+i];
                rb+=(pixel&0xff00ff)*weight;
                g+=(pixel&0xff00)*weight;
            }
            dst[y*w+x]=((rb>>8)&0xff00ff)|((g>>8)&0xff00);
        }
    }
}

#include "nature.h"

struct sky { struct jupiter planet; double center_y,spacing; };
static void backdrop(uint32_t *dst,int w,int h,double t,time_t utc,struct sky *sky) {
    const unsigned char (*pal)[3]=scene.colors;
    const unsigned bg=scene.background;
    const int base[3]={bg>>16,(bg>>8)&255,bg&255};
    const double time=scene.motion_offset+t*scene.motion_speed*.01;
    const double strength=scene.glow_level*.01;
    const int light=(base[0]*3+base[1]*6+base[2])>1440;
    for(int i=0;i<w*h;i++) dst[i]=bg;
    if(scene.shape==6){draw_picture(dst,w,h,time);return;}
    const double center_y=h*.5-scene.lift;
    const int space=scene.shape>=WHIRLPOOL;
    const double pitch=(space ? fmin(w/320.,h/200.) : fmin(w/210.,h/180.))*scene.size*.01;
    const int level=scene.detail-1;
    // The small fonts fill more of each cell, especially at 3x4.
    const double ink=level==3 ? .64 : level==2 ? .89 : 1.;
    const double cw=widths[level],ch=heights[level];
    const double motion=scene.motion ? time : 0;
    const int planet_view=scene.shape==JUPITER;
    const unsigned char *grid=NULL;
    if(planet_view){
        sky->planet=jupiter_at(utc,pitch,widths[level]);
        sky->center_y=center_y;
        sky->spacing=pitch;
    } else if(!space) grid=scene.shape>=LUNA ? scenery(motion) : grids[scene.shape];
    const struct pose pose=pose_at(time);

    // Scale changes the figure, detail changes the sampling grid. Ultra's
    // 3x4 cells need their own vertical stride to keep circles round.
    const double dx=widths[level]/pitch,dy=heights[level]/pitch;
    struct extent bounds=space ? space_extent() : (struct extent){COLS/2,COLS/2,ROWS*3/4};
    int nx=fmin(bounds.left/dx,w*.5/cw),end=fmin(bounds.right/dx,w*.5/cw);
    int ny=bounds.height/dy;
    struct projection_rows rows;
    if(space){
        rows.last=-bounds.height;
        rows.time=fmod(motion,12.)*(M_PI/6);
    }
    int left=w,right=0,top=h,bottom=0;
    for(int j=-ny;j<ny;j++){
        double v=(j+.5)*dy;
        int y0=(int)(center_y+j*ch);
        int y1=(int)(center_y+(j+1)*ch);
        if(y0<0 || y1>h) continue;
        if(space && scene.shape!=KOI) project_rows(&rows,v,(nx-.5)*dx,(end-.5)*dx);
        for(int i=-nx;i<end;i++){
            unsigned char cell[4];
            int x0=(int)(w*.5+i*cw),x1=(int)(w*.5+(i+1)*cw);
            unsigned k=((unsigned)j<<16)+(unsigned)i;
            double density=0,tint=0;
            if(space){
                double u=(i+.5)*dx;
                // Thin fins and scales need one sample per character.
                if(scene.shape==KOI)
                    density=koi_sample(u,v,rows.time,&tint)*(.75+.5*unit(k));
                else density=space_sample(&rows,u,k,&tint);
                if(density<.001) continue;
                static const char ramp[]=" .:-+xoXH8#@";
                cell[1]=byte(235*density);
                cell[0]=density<.064 ? ' ' : ramp[glyph_index(cell[1],hash(k))];
                cell[2]=byte(217*density);
                cell[3]=0;
            } else if(planet_view){
                if(!jupiter_cell(&sky->planet,(i+.5)*dx,v,k,cell)) continue;
            } else if(!sample_cell(&pose,grid,(i+.5)*dx,v,cell)) continue;
            if(cell[0]==' ' && (!scene.glow_level || (!cell[2] && !cell[3]))) continue;
            if(scene.radius){
                if(x0<left) left=x0;
                if(x1>right) right=x1;
                if(y0<top) top=y0;
                if(y1>bottom) bottom=y1;
            }
            double pulse=scene.shimmer?sin(time*(1.1+unit(k)*1.2)+unit(k+17)*6.28):0;
            double shine=cell[1]/255.*(1.11+.22*pulse);
            double halo=(cell[2]*.21+cell[3]*.71)/255.*(.9+.12*unit(k+50));
            unsigned fg[3], glow[3];
            if(space){
                const unsigned char *accent=scene.custom_sky ? scene.moon_color : pal[0];
                density*=1+.22*pulse;
                halo=fade(density*.85*strength);
                for(int c=0;c<3;c++){
                    double text=pal[0][c]+tint*(accent[c]-pal[0][c]);
                    double gas=pal[1][c]+tint*.8*(accent[c]-pal[1][c]);
                    glow[c]=byte(base[c]+halo*(gas-base[c]));
                    fg[c]=glow[c]+(text-glow[c])*fade(density*1.35+.10);
                }
            } else if(planet_view){
                const unsigned char *accent=scene.custom_sky ? scene.moon_color : pal[0];
                double moon=cell[3]/255.;
                halo=cell[2]/140.;
                for(int c=0;c<3;c++){
                    double text=pal[0][c]+moon*(accent[c]-pal[0][c]);
                    double tint=pal[1][c]+moon*(base[c]+.55*(accent[c]-base[c])-pal[1][c]);
                    glow[c]=byte(base[c]+strength*halo*(tint-base[c]));
                    fg[c]=glow[c]+(text-glow[c])*fmin(1.,shine*1.24+.1)*ink;
                }
            } else for(int c=0;c<3;c++){
                glow[c]=byte(base[c]+strength*(halo*(pal[1][c]-(int)base[c])+(light?-1:1)*cell[2]*.14*shine));
                fg[c]=glow[c]+(pal[0][c]-(int)glow[c])*fmin(1.,shine+.16)*ink;
            }
            if(scene.glow_level && (cell[2] || cell[3])){
                uint32_t color=rgb(glow[0],glow[1],glow[2]);
                for(int b=y0;b<y1;b++) for(int a=x0;a<x1;a++) {
                    int grain=(hash(b*w+a)&15)-8;
                    dst[b*w+a]=halo*strength<.1 ? color : rgb((int)glow[0]+grain,(int)glow[1]+grain,(int)glow[2]+grain);
                }
            }
            if(cell[0]==' ') continue;
            unsigned color=rgb(fg[0],fg[1],fg[2]);
            int flash=pulse>.91 && cell[1]>120;
            if(level<2){
                int size=2-level;
                unsigned letter=flash ? "@#%&8MX"[hash(k+(unsigned)(time*.38))%7] : cell[0];
                glyph(dst,w,h,(x0+x1-5*size)/2,(y0+y1-7*size)/2,size,letter,color);
            } else {
                unsigned seed=hash(k);
                int index=flash ? 9+(int)(seed%3) : glyph_index(cell[1],seed);
                const unsigned char *bits=level==2 ? small[index] : tiny[index];
                int rows=level==2 ? 5 : 4;
                for(int b=0;b<rows && y0+b<y1;b++)
                    for(int a=0;a<3 && x0+a<x1;a++)
                        if(bits[b]&(4>>a)) dst[(y0+b)*w+x0+a]=color;
            }
        }
    }
    if(scene.radius && right>left)
        blur_figure(dst,w,h,fmax(0,left-6),top-8,fmin(w,right+6),bottom+8);
}

// Each output buffer keeps its own backdrop and the positions of any
// overlays that must be erased before drawing the next frame.
struct frame_cache { struct ham_box hamster; int valid; time_t utc; struct sky sky; struct patches patches; };

static void draw_at(uint32_t *dst,int w,int h,double t,struct frame_cache *cache,time_t utc) {
    int still=!moving_backdrop();
    struct sky local={0};
    struct sky *sky=cache ? &cache->sky : &local;
    struct patches *patches=still && cache ? &cache->patches : NULL;
    int reuse=patches && cache->valid && cache->utc==utc;
    if(is_pet(scene.shape)){
        struct ham_box old=cache?cache->hamster:(struct ham_box){0};
        patches=cache?&cache->patches:NULL;
        if(!old.w){
            if(patches) patches->count=patches->used=0;
            for(int i=0;i<w*h;i++) dst[i]=scene.background;
        } else {
            restore_patches(patches,dst,w);
            int end=fmin(w,old.x+old.w),bottom=fmin(h,old.y+old.h);
            for(int y=fmax(0,old.y);y<bottom;y++)
                for(int x=fmax(0,old.x);x<end;x++) dst[y*w+x]=scene.background;
        }
        struct ham_box cur=ham_draw(dst,w,h,patches,scene.motion_offset+t*scene.motion_speed*.01);
        if(cache){cache->hamster=cur;cache->valid=0;}
    } else if(reuse){
        restore_patches(patches,dst,w);
    } else {
        if(is_nature(scene.shape) || is_architecture(scene.shape)) landscape_draw(dst,w,h,scene.motion_offset+t*scene.motion_speed*.01);
        else if(is_reef(scene.shape) && (scene.shape!=MANTA || scene.custom_sky))
            reef_draw(dst,w,h,scene.motion_offset+t*scene.motion_speed*.01);
        else backdrop(dst,w,h,t,utc,sky);
        if(cache){
            cache->hamster.w=0;
            cache->patches.count=cache->patches.used=0;
            cache->valid=still;
            cache->utc=utc;
        }
    }
    if(scene.shape>=JUPITER && scene.shape<=KOI && scene.stars && (!reuse || moving_stars())){
        double motion=scene.motion_offset+t*scene.motion_speed*.01;
        draw_stars(dst,w,h,scene.shape==JUPITER ? &sky->planet : NULL,sky->center_y,sky->spacing,motion,moving_stars() ? patches : NULL);
    }
    const unsigned bg=scene.background;
    const double time=scene.snow_offset+t*scene.speed*.01;
    for(int i=0;i<scene.snow;i++){
        if(scene.season>=PETALS){
            drifting_sprite(dst,w,h,patches,i,time);
            continue;
        }
        double z=unit(i+812);
        int x=w*unit(i+22)+sin(time*.61+5*i)*h*.018;
        int y=fmod(unit(i+93)+time*(.023+.066*z),1.)*(h+20)-10;
        int a=56+z*168;
        int size=1+(z>.92 && h>=900);
        if(x<0 || y<0 || x+5*size>w || y+7*size>h) continue;
        save_patch(patches,dst,w,y*w+x,5*size,7*size);
        glyph(dst,w,h,x,y,size,".*+:x'/;"[hash(i)%8],
              blend(bg,scene.snow_color,a));
    }
}

static inline double now(void) {
#ifdef _WIN32
    LARGE_INTEGER ticks,frequency;
    QueryPerformanceCounter(&ticks);
    QueryPerformanceFrequency(&frequency);
    return (double)ticks.QuadPart/frequency.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec+t.tv_nsec/1e9;
#endif
}
// All outputs share an anchor, including previews launched after a speed edit.
static time_t orbit_time(double mono) {
    double elapsed=fmax(0,mono-scene.orbit_at);
    if((scene.snow || moving_stars()) && !moving_backdrop())
        elapsed=floor(elapsed*orbit_fps())/orbit_fps();
    return (time_t)(scene.orbit_utc+elapsed*scene.orbit_rate);
}

static void draw(uint32_t *dst,int w,int h,double t,struct frame_cache *cache) {
    time_t utc=0;
    if(scene.shape==JUPITER) utc=scene.orbit_rate ? orbit_time(now()) : time(NULL);
    draw_at(dst,w,h,t,cache,utc);
}
