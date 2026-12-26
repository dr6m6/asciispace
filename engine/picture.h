// FFmpeg writes one binary RGB24 PPM or an older grayscale PGM.
#include <ctype.h>
#define PIC_W 1280
#define PIC_H 720
static struct {
    int w,h;
    unsigned char gray[PIC_W*PIC_H];
    unsigned char rgb[PIC_W*PIC_H][3];
} picture;

static int load_picture(void) {
    FILE *f=fopen("image.gray","rb");
    if(!f) return 0;
    int w=0,h=0,ok=0,maxval;
    int magic=fgetc(f),kind=fgetc(f);
    int color=magic=='P' && kind=='6';
    if(color || (magic=='P' && kind=='5')){
        // Consume just one separator after the maximum. Raster bytes may
        // themselves be spaces or newlines.
        if(isspace(fgetc(f)) && fscanf(f,"%5d %5d %5d",&w,&h,&maxval)==3 &&
           w>0 && w<=PIC_W && h>0 && h<=PIC_H && maxval==255 && isspace(fgetc(f))){
            size_t n=w*h;
            size_t read=color ? fread(picture.rgb,3,n,f) : fread(picture.gray,1,n,f);
            ok=read==n && fgetc(f)==EOF && !ferror(f);
        }
    } else {
        // Old imports had a 210x79 landscape box in a 320x120 text grid.
        // Remove its outer padding without cropping dark areas in the photo.
        rewind(f);
        unsigned char old[ROWS*COLS];
        if(fread(old,1,sizeof(old),f)==sizeof(old) && fgetc(f)==EOF){
            int margin=20;
            for(int y=0;y<margin;y++) for(int x=55;x<265;x++){
                if(old[y*COLS+x] || old[(ROWS-1-y)*COLS+x]) margin=y;
            }
            int lines=margin==20?79:ROWS-margin*2;
            w=210; h=lines*3/2;
            for(int y=0;y<h;y++)
                memcpy(picture.gray+y*w,old+(margin+y*lines/h)*COLS+55,w);
            ok=1;
        }
    }
    fclose(f);
    if(ok){
        picture.w=w; picture.h=h;
        // Luma selects glyph density in both modes. Keep old imports neutral
        // when switching from a color image to a saved grayscale template.
        for(int i=0;i<w*h;i++){
            unsigned char *p=picture.rgb[i];
            if(color) picture.gray[i]=(299*p[0]+587*p[1]+114*p[2]+500)/1000;
            else p[0]=p[1]=p[2]=picture.gray[i];
        }
    }
    return ok;
}

// Shared by imported pictures and built-in scenes.
static const int widths[]={12,6,4,3}, heights[]={18,9,6,4};
// Pixel fonts for the two densest text grids. Rows are three bits wide.
// Space, dot, colon, dash, plus, x, o, X, H, 8, #, @.
static const unsigned char small[][5]={
    {0},{0,0,0,0,2},{0,2,0,2,0},{0,0,7,0,0},
    {0,2,7,2,0},{0,5,2,5,0},{0,2,5,7,0},{5,5,2,5,5},
    {5,5,7,5,5},{7,5,7,5,7},{5,7,5,7,5},{7,5,7,6,7}
};
static const unsigned char tiny[][4]={
    {0},{0,0,2,0},{2,0,2,0},{0,7,0,0},
    {2,7,2,0},{5,2,5,0},{2,5,3,0},{5,2,2,5},
    {5,7,5,5},{7,5,7,7},{5,7,7,5},{7,7,5,7}
};

static int glyph_index(int lum,unsigned seed) {
    int index=byte(lum+(int)((seed>>8)&31)-15)*12/256;
    return index ? index : 1;
}

static uint32_t blend(unsigned from, const unsigned char to[3],int a) {
    int r=from>>16,g=(from>>8)&255,b=from&255;
    return rgb(r+((to[0]-r)*a)/255,g+((to[1]-g)*a)/255,b+((to[2]-b)*a)/255);
}

static uint32_t picture_color(int sample,int letter,int flicker) {
    const unsigned char *src=picture.rgb[sample];
    int flip=scene.invert ? 255 : 0;
    const unsigned char color[3]={src[0]^flip,src[1]^flip,src[2]^flip};
    if(!letter) return blend(scene.background,color,105*scene.glow_level/100);
    if(flicker) return blend(0,color,255+flicker);
    return rgb(color[0],color[1],color[2]);
}

static void draw_picture(uint32_t *dst,int w,int h,double t) {
    const int level=scene.detail-1, cw=widths[level], ch=heights[level];
    double sx=(double)w/picture.w,sy=(double)h/picture.h;
    if(scene.framing==IMAGE_FIT) sx=sy=fmin(sx,sy);
    if(scene.framing==IMAGE_CROP) sx=sy=fmax(sx,sy);
    double zoom=scene.size*.01;
    double across=picture.w*sx*zoom/cw,down=picture.h*sy*zoom/ch;
    // Round outward for full coverage on displays with partial edge cells.
    int cols=fmax(1,scene.framing==IMAGE_FIT ? round(across) : ceil(across));
    int rows=fmax(1,scene.framing==IMAGE_FIT ? round(down) : ceil(down));
    int ox=floor((w-cols*cw)*(scene.align_x*.01)+.5);
    int oy=floor((h-rows*ch)*(scene.align_y*.01)+.5);
    // Only visit visible cells, even for an extreme panorama on a tall screen.
    int first=ox<0 ? -ox/cw : 0,last=fmin(cols,(w-ox+cw-1)/cw);
    int top=oy<0 ? -oy/ch : 0,bottom=fmin(rows,(h-oy+ch-1)/ch);
    // Precompute horizontal sampling and letter masks once per column.
    struct span {int x,left,right,sx[12]; unsigned char bit[12];};
    struct span spans[last-first];
    for(int i=first;i<last;i++){
        struct span *s=&spans[i-first];
        s->x=ox+i*cw;
        s->left=(4LL*i+1)*picture.w/(4*cols);
        s->right=(4LL*i+3)*picture.w/(4*cols);
        for(int k=0;k<cw;k++){
            s->sx[k]=((int64_t)i*picture.w+(2*k+1)*picture.w/(2*cw))/cols;
            s->bit[k]=level<2 ? 16>>(k>>(level==0)) : 4>>k;
        }
    }
    uint32_t ink[256],glow[256];
    int pulse[256];
    for(int i=0;i<256;i++){
        ink[i]=blend(scene.background,scene.colors[0],byte(sqrt(i*255.)*1.06));
        glow[i]=blend(scene.background,scene.colors[1],i*105*scene.glow_level/25500);
        pulse[i]=scene.shimmer?round(16*sin(t*(1.1+unit(i))+i*2.4)):0;
    }
    for(int j=top;j<bottom;j++){
        int y=oy+j*ch;
        int y1=y+ch;
        if(y1<=0 || y>=h) continue;
        int sy[18];
        for(int b=0;b<ch;b++)
            sy[b]=((int64_t)j*picture.h+(2*b+1)*picture.h/(2*ch))/rows*picture.w;
        int line[18];
        for(int b=0;b<ch;b++){
            line[b]=level<2?(b>>(level==0))-1:b;
        }
        for(int i=first;i<last;i++){
            const struct span *s=&spans[i-first];
            int x=s->x,x1=x+cw;
            if(x1<=0 || x>=w) continue;
            int a=s->left,b=s->right;
            const unsigned char *src=picture.gray;
            int u=sy[ch/4],v=sy[ch*3/4];
            int lum=(src[u+a]+src[v+a]+src[u+b]+src[v+b]+2)/4;
            if(scene.invert) lum=255-lum;
            if(lum<8) continue;
            unsigned seed=hash((unsigned)j*cols+i);
            int flicker=pulse[seed&255];
            int value=byte(lum+(flicker*lum)/255);
            int index=glyph_index(lum,seed);
            if(flicker>14 && index>=9) index=9+seed%3;
            static const char ramp[]=" .:-+xoXH8#@";
            const unsigned char *bits=level==3?tiny[index]:level==2?small[index]:font[(int)ramp[index]];
            for(int dy=0;dy<ch;dy++){
                if((unsigned)(y+dy)>=(unsigned)h) continue;
                int r=line[dy];
                unsigned mask=level<2 ? ((unsigned)r<7?bits[r]:0) : (r<5?bits[r]:0);
                for(int dx=0;dx<x1-x;dx++){
                    if((unsigned)(x+dx)>=(unsigned)w) continue;
                    unsigned bit=s->bit[dx];
                    // Sample the original edges inside the letter as well.
                    int sample=sy[dy]+s->sx[dx];
                    if(scene.original_colors){
                        dst[(y+dy)*w+x+dx]=picture_color(sample,mask&bit,flicker);
                        continue;
                    }
                    int p=src[sample];
                    if(scene.invert) p=255-p;
                    dst[(y+dy)*w+x+dx]=(mask&bit)?ink[(value+p*3)/4]:glow[p];
                }
            }
        }
    }
}
