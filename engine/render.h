#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "assets.h"

struct scene {
    int shape, palette, size, breathe, shimmer, snow, speed, fps;
    unsigned background;
};
static struct scene scene = {0,0,90,1,1,32,100,12,0x010101};

// Imported files are reduced to a single 38,400-byte luminance map by the panel.
static unsigned char imported[ROWS*COLS*4];
static int load_picture(void) {
    FILE *f=fopen("image.gray","rb");
    if(!f) return 0;
    unsigned char gray[ROWS*COLS];
    size_t n=fread(gray,1,sizeof(gray),f);
    fclose(f);
    if(n!=sizeof(gray)) return 0;
    static const char ramp[]="  .,:-+x*oX0MH8#@";
    for(int y=0;y<ROWS;y++) for(int x=0;x<COLS;x++){
        int i=y*COLS+x;
        unsigned char *cell=&imported[i*4];
        int sum=0;
        for(int v=-3;v<=3;v++) for(int u=-4;u<=4;u++){
            if((unsigned)(x+u)<COLS && (unsigned)(y+v)<ROWS)
                sum+=gray[i+u+v*COLS];
        }
        cell[0]=ramp[gray[i]*(sizeof(ramp)-1)/256];
        cell[1]=gray[i];
        cell[2]=gray[i]*.72;
        cell[3]=sum/63;
    }
    return 1;
}

static int parse(const char *s) {
    struct scene a;
    if (sscanf(s,"%d %d %d %d %d %d %d %d %6x",&a.shape,&a.palette,&a.size,
               &a.breathe,&a.shimmer,&a.snow,&a.speed,&a.fps,&a.background)!=9 ||
        (unsigned)a.shape>sizeof(grids)/sizeof(*grids) ||
        (unsigned)a.palette>=sizeof(palettes)/sizeof(*palettes) ||
        a.size<40 || a.size>100 || (unsigned)a.breathe>1 || (unsigned)a.shimmer>1 ||
        (unsigned)a.snow>240 || a.speed<25 || a.speed>200 || a.fps<4 || a.fps>120)
        return 0;
    if(a.shape==6 && !load_picture()) return 0;
    scene=a;
    return 1;
}

static uint32_t hash(uint32_t x) {
    x ^= x>>16; x*=0x7feb352dU; x^=x>>15; x*=0x846ca68bU;
    return x^(x>>16);
}
static double unit(uint32_t x) { return hash(x)/4294967296.; }
static int byte(int n) { return n<0?0:n>255?255:n; }
static uint32_t rgb(int r,int g,int b) {
    return (byte(r)<<16)|(byte(g)<<8)|byte(b);
}
static int animated(void) { return scene.breathe || scene.shimmer || scene.snow; }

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
    const unsigned char (*pal)[3]=palettes[scene.palette];
    const unsigned bg=scene.background;
    const int base[3]={bg>>16,(bg>>8)&255,bg&255};
    const double time=t*scene.speed*.01;
    const int light=(base[0]*3+base[1]*6+base[2])>1440;
    const double phase=scene.breathe ? sin(time*.83) : 0;
    const double pitch=fmin(w/210.,h/120./1.5)*scene.size*.01;
    const double spacing=pitch*(1+.021*phase);
    const int size=spacing>=10.8?2:1;
    const unsigned char *grid=scene.shape==6 ? imported : grids[scene.shape];
    for(int i=0;i<w*h;i++) dst[i]=bg;

    // Project the text grid without allocating a scaled image. At smaller sizes
    // use a coarser sampling stride so neighbouring letters remain separate.
    const double step=fmax(1.,5.85/pitch);
    int nx=(int)(COLS/2/step),ny=(int)(ROWS/2/step);
    for(int j=-ny;j<ny;j++){
        double v=(j+.5)*step;
        int y=(int)(h*.5+v*spacing*1.5);
        int row=(int)(v+ROWS*.5);
        int y0=(int)(h*.5+j*step*spacing*1.5);
        int y1=(int)(h*.5+(j+1)*step*spacing*1.5);
        if(y0<0 || y1>h) continue;
        for(int i=-nx;i<nx;i++){
            int col=(int)((i+.5)*step+COLS*.5);
            int k=row*COLS+col;
            const unsigned char *cell=&grid[4*k];
            if(cell[0]==' ' && !cell[2] && !cell[3]) continue;
            int x0=(int)(w*.5+i*step*spacing),x1=(int)(w*.5+(i+1)*step*spacing);
            if(x0<0 || x1>w) continue;
            int x=(x0+x1)/2;
            double pulse=scene.shimmer?sin(time*(1.1+unit(k)*1.2)+unit(k+17)*6.28):0;
            double shine=cell[1]/255.*(1.11+.22*pulse+.06*phase);
            double halo=(cell[2]*.21+cell[3]*.71)/255.*(.9+.12*unit(k+50)+.13*phase);
            unsigned fg[3], glow[3];
            for(int c=0;c<3;c++){
                glow[c]=byte(base[c]+halo*(pal[1][c]-(int)base[c])+(light?-1:1)*cell[2]*.14*shine);
                fg[c]=glow[c]+((light?pal[1][c]/3:pal[0][c])-(int)glow[c])*fmin(1.,shine+.16);
            }
            if(cell[2] || cell[3]){
                uint32_t color=rgb(glow[0],glow[1],glow[2]);
                for(int b=y0;b<y1;b++) for(int a=x0;a<x1;a++) {
                    int grain=(hash(b*w+a)&15)-8;
                    dst[b*w+a]=halo<.1 ? color : rgb((int)glow[0]+grain,(int)glow[1]+grain,(int)glow[2]+grain);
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
    const int still=!scene.breathe && !scene.shimmer;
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
    const unsigned char (*pal)[3]=palettes[scene.palette];
    const unsigned bg=scene.background;
    const int base[3]={bg>>16,(bg>>8)&255,bg&255};
    const int light=(base[0]*3+base[1]*6+base[2])>1440;
    const double time=t*scene.speed*.01;
    for(int i=0;i<scene.snow;i++){
        double z=unit(i+812);
        int x=w*unit(i+22)+sin(time*.61+5*i)*h*.018;
        int y=fmod(unit(i+93)+time*(.023+.066*z),1.)*(h+20)-10;
        int a=(light?-1:1)*(56+z*168);
        int size=1+(z>.92 && h>=900);
        if(x<0 || y<0 || x+5*size>w || y+7*size>h) continue;
        if(still && cache){
            struct flake *f=&cache->flakes[cache->count++];
            f->pos=y*w+x; f->size=size;
            for(int j=0;j<7*size;j++)
                memcpy(f->pixels+j*5*size,dst+f->pos+j*w,5*size*sizeof(*dst));
        }
        glyph(dst,w,h,x,y,size,".*+:x'/;"[hash(i)%8],
              rgb(base[0]+a*pal[0][0]/255,base[1]+a*pal[0][1]/255,base[2]+a*pal[0][2]/255));
    }
}
