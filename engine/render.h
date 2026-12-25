#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "assets.h"

struct scene {
    int shape, palette, size, breathe, shimmer, snow, speed, fps;
    int lift;
    unsigned background;
    double motion_offset,snow_offset;
    int detail,glow_level,invert,motion,motion_speed;
    unsigned char snow_color[3];
    unsigned char colors[2][3];
};
static struct scene scene;
static int load_picture(void);

static int parse_at(const char *s,double t) {
    struct scene a={.detail=3,.glow_level=100};
    unsigned ink,glow,snow=0xf4f7ff;
    int n=sscanf(s,"%d %d %d %d %d %d %d %d %6x %d %6x %6x %6x %d %d %d %d",&a.shape,&a.palette,&a.size,
               &a.breathe,&a.shimmer,&a.snow,&a.speed,&a.fps,&a.background,&a.detail,&ink,&glow,&snow,&a.glow_level,
               &a.invert,&a.motion,&a.motion_speed);
    if(n<17) a.motion_speed=a.speed;
    if ((n!=9 && n!=12 && n!=14 && n!=17) || (unsigned)a.glow_level>200 || a.detail<1 || a.detail>4 ||
        (unsigned)a.invert>1 || (unsigned)a.motion>1 || a.motion_speed<1 || a.motion_speed>200 ||
        (unsigned)a.shape>sizeof(grids)/sizeof(*grids) ||
        (unsigned)a.palette>=sizeof(palettes)/sizeof(*palettes) ||
        a.size<25 || a.size>(a.shape==6?200:100) || (unsigned)a.breathe>1 || (unsigned)a.shimmer>1 ||
        (unsigned)a.snow>240 || a.speed<1 || a.speed>200 || a.fps<4 || a.fps>120)
        return 0;
    if(a.shape==6 && !load_picture()) return 0;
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

// The lock widget rises from the desktop position. On return the desktop
// starts at the last submitted height, including interrupted transitions.
static inline double slide(double seconds) {
    double t=fmin(1.,fmax(0.,seconds/.40));
    return t*t*(3-2*t);
}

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

static int moving_backdrop(void) {
    return scene.breathe || scene.shimmer || (scene.shape!=6 && scene.motion);
}
static int animated(void) { return moving_backdrop() || scene.snow; }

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

static void backdrop(uint32_t *dst,int w,int h,double t) {
    const unsigned char (*pal)[3]=scene.colors;
    const unsigned bg=scene.background;
    const int base[3]={bg>>16,(bg>>8)&255,bg&255};
    const double time=scene.motion_offset+t*scene.motion_speed*.01;
    const double strength=scene.glow_level*.01;
    const int light=(base[0]*3+base[1]*6+base[2])>1440;
    const double phase=scene.breathe ? sin(time*.83) : 0;
    for(int i=0;i<w*h;i++) dst[i]=bg;
    if(scene.shape==6){draw_picture(dst,w,h,time,phase);return;}
    const double center_y=h*.5-scene.lift;
    const double pitch=fmin(w/210.,h/120./1.5)*scene.size*.01;
    const double spacing=pitch*(1+.021*phase);
    const int size=spacing>=10.8?2:1;
    const unsigned char *grid=grids[scene.shape];
    const struct pose pose=pose_at(time);

    // Project the text grid without allocating a scaled image. At smaller sizes
    // use a coarser sampling stride so neighbouring letters remain separate.
    const double step=fmax(1.,5.85/pitch);
    int nx=(int)(COLS/2/step),ny=(int)(ROWS/2/step);
    for(int j=-ny;j<ny;j++){
        double v=(j+.5)*step;
        int y=(int)(center_y+v*spacing*1.5);
        int row=(int)(v+ROWS*.5);
        int y0=(int)(center_y+j*step*spacing*1.5);
        int y1=(int)(center_y+(j+1)*step*spacing*1.5);
        if(y0<0 || y1>h) continue;
        for(int i=-nx;i<nx;i++){
            int col=(int)((i+.5)*step+COLS*.5);
            int k=row*COLS+col;
            const unsigned char *cell=&grid[4*k];
            unsigned char sample[4];
            if(scene.motion){
                if(!moving_cell(&pose,grid,(i+.5)*step,v*1.5,sample)) continue;
                cell=sample;
            }
            if(cell[0]==' ' && (!scene.glow_level || (!cell[2] && !cell[3]))) continue;
            int x0=(int)(w*.5+i*step*spacing),x1=(int)(w*.5+(i+1)*step*spacing);
            if(x0<0 || x1>w) continue;
            int x=(x0+x1)/2;
            double pulse=scene.shimmer?sin(time*(1.1+unit(k)*1.2)+unit(k+17)*6.28):0;
            double shine=cell[1]/255.*(1.11+.22*pulse+.06*phase);
            double halo=(cell[2]*.21+cell[3]*.71)/255.*(.9+.12*unit(k+50)+.13*phase);
            unsigned fg[3], glow[3];
            for(int c=0;c<3;c++){
                glow[c]=byte(base[c]+strength*(halo*(pal[1][c]-(int)base[c])+(light?-1:1)*cell[2]*.14*shine));
                fg[c]=glow[c]+(pal[0][c]-(int)glow[c])*fmin(1.,shine+.16);
            }
            if(scene.glow_level && (cell[2] || cell[3])){
                uint32_t color=rgb(glow[0],glow[1],glow[2]);
                for(int b=y0;b<y1;b++) for(int a=x0;a<x1;a++) {
                    int grain=(hash(b*w+a)&15)-8;
                    dst[b*w+a]=halo*strength<.1 ? color : rgb((int)glow[0]+grain,(int)glow[1]+grain,(int)glow[2]+grain);
                }
            }
            unsigned ch=cell[0];
            if(ch!=' '){
                if(pulse>.91 && cell[1]>120) ch="@#%&8MX"[hash(k+(unsigned)(time*.38))%7];
                glyph(dst,w,h,x-2*size,y-3*size,size,ch,rgb(fg[0],fg[1],fg[2]));
            }
        }
    }
}

// Only save pixels under moving glyphs. Rewind in reverse order when
// flakes overlap. Each Wayland buffer keeps its own history until release.
struct flake { int pos,size; uint32_t pixels[10*14]; };
struct snow_cache { int valid,count; struct flake flakes[240]; };

static void draw(uint32_t *dst,int w,int h,double t,struct snow_cache *cache) {
    const int still=!moving_backdrop();
    if(still && cache && cache->valid){
        while(cache->count){
            struct flake *f=&cache->flakes[--cache->count];
            int width=5*f->size;
            for(int j=0;j<7*f->size;j++)
                memcpy(dst+f->pos+j*w,f->pixels+j*width,width*sizeof(*dst));
        }
    } else {
        backdrop(dst,w,h,t);
        if(cache){cache->count=0; cache->valid=still;}
    }
    const unsigned bg=scene.background;
    const double time=scene.snow_offset+t*scene.speed*.01;
    for(int i=0;i<scene.snow;i++){
        double z=unit(i+812);
        int x=w*unit(i+22)+sin(time*.61+5*i)*h*.018;
        int y=fmod(unit(i+93)+time*(.023+.066*z),1.)*(h+20)-10;
        int a=56+z*168;
        int size=1+(z>.92 && h>=900);
        if(x<0 || y<0 || x+5*size>w || y+7*size>h) continue;
        if(still && cache){
            struct flake *f=&cache->flakes[cache->count++];
            f->pos=y*w+x; f->size=size;
            for(int j=0;j<7*size;j++)
                memcpy(f->pixels+j*5*size,dst+f->pos+j*w,5*size*sizeof(*dst));
        }
        glyph(dst,w,h,x,y,size,".*+:x'/;"[hash(i)%8],
              blend(bg,scene.snow_color,a));
    }
}
