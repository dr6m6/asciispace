// FFmpeg's binary PGM preserves the image bounds, with no wallpaper padding.
#define PIC_W 1280
#define PIC_H 720
static struct {
    int w,h;
    unsigned char gray[PIC_W*PIC_H];
} picture;

static int load_picture(void) {
    FILE *f=fopen("image.gray","rb");
    if(!f) return 0;
    int w=0,h=0,ok=0;
    if(fscanf(f,"P5\n%5d %5d\n255",&w,&h)==2 && fgetc(f)=='\n' &&
       w>0 && w<=PIC_W && h>0 && h<=PIC_H){
        size_t n=w*h;
        ok=fread(picture.gray,1,n,f)==n && fgetc(f)==EOF;
    }
    if(!ok){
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
    if(ok){ picture.w=w; picture.h=h; }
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

static void draw_picture(uint32_t *dst,int w,int h,double t,double phase) {
    const int level=scene.detail-1, cw=widths[level], ch=heights[level];
    double scale=fmin((double)w/picture.w,(double)h/picture.h)*scene.size*.01;
    int cols=fmax(1,round(picture.w*scale/cw)),rows=fmax(1,round(picture.h*scale/ch));
    double zoom=1+.021*phase;
    // Keep the grid attached to the picture during breathing. Clip the
    // overscan before sampling, so larger zooms don't cost more per frame.
    int first=fmax(0,floor((cols-w/(zoom*cw))*.5));
    int top=fmax(0,floor((rows-h/(zoom*ch))*.5));
    // Precompute horizontal sampling and letter masks once per column.
    // A breathing cell grows by at most one pixel beyond 12 x 18.
    struct span {int x,n,left,right,sx[13]; unsigned char bit[13];};
    struct span spans[cols-2*first];
    for(int i=first;i<cols-first;i++){
        struct span *s=&spans[i-first];
        s->x=round((w+(2*i-cols)*cw*zoom)*.5);
        s->n=round((w+(2*i+2-cols)*cw*zoom)*.5)-s->x;
        s->left=(4*i+1)*picture.w/(4*cols);
        s->right=(4*i+3)*picture.w/(4*cols);
        for(int k=0;k<s->n;k++){
            s->sx[k]=(i*picture.w+(2*k+1)*picture.w/(2*s->n))/cols;
            int col=k*cw/s->n;
            s->bit[k]=level<2 ? 16>>(col>>(level==0)) : 4>>col;
        }
    }
    uint32_t ink[256],glow[256];
    int pulse[256];
    for(int i=0;i<256;i++){
        ink[i]=blend(scene.background,scene.colors[0],byte(sqrt(i*255.)*1.06));
        glow[i]=blend(scene.background,scene.colors[1],i*105*scene.glow_level/25500);
        pulse[i]=scene.shimmer?round(16*sin(t*(1.1+unit(i))+i*2.4)):0;
    }
    for(int j=top;j<rows-top;j++){
        int y=round((h+(2*j-rows)*ch*zoom)*.5);
        int y1=round((h+(2*j+2-rows)*ch*zoom)*.5);
        if(y1<=0 || y>=h) continue;
        int sy[19];
        for(int b=0;b<y1-y;b++)
            sy[b]=(j*picture.h+(2*b+1)*picture.h/(2*(y1-y)))/rows*picture.w;
        int line[19];
        for(int b=0;b<y1-y;b++){
            int row=b*ch/(y1-y);
            line[b]=level<2?(row>>(level==0))-1:row;
        }
        for(int i=first;i<cols-first;i++){
            const struct span *s=&spans[i-first];
            int x=s->x,x1=x+s->n;
            if(x1<=0 || x>=w) continue;
            int a=s->left,b=s->right;
            const unsigned char *src=picture.gray;
            int u=sy[(y1-y)/4],v=sy[(y1-y)*3/4];
            int lum=(src[u+a]+src[v+a]+src[u+b]+src[v+b]+2)/4;
            if(scene.invert) lum=255-lum;
            if(lum<8) continue;
            unsigned seed=hash(j*cols+i);
            int flicker=pulse[seed&255];
            int value=byte(lum+(flicker*lum)/255);
            int index=glyph_index(lum,seed);
            if(flicker>14 && index>=9) index=9+seed%3;
            static const char ramp[]=" .:-+xoXH8#@";
            const unsigned char *bits=level==3?tiny[index]:level==2?small[index]:font[(int)ramp[index]];
            for(int dy=0;dy<y1-y;dy++){
                if((unsigned)(y+dy)>=(unsigned)h) continue;
                int r=line[dy];
                unsigned mask=level<2 ? ((unsigned)r<7?bits[r]:0) : (r<5?bits[r]:0);
                for(int dx=0;dx<x1-x;dx++){
                    if((unsigned)(x+dx)>=(unsigned)w) continue;
                    unsigned bit=s->bit[dx];
                    // Sample the original edges inside the letter as well.
                    int p=src[sy[dy]+s->sx[dx]];
                    if(scene.invert) p=255-p;
                    dst[(y+dy)*w+x+dx]=(mask&bit)?ink[(value+p*3)/4]:glow[p];
                }
            }
        }
    }
}
