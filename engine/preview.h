#include "thumbnail.h"

// Keep the stream dimensions stable when toggling Fit/100% or using a
// portrait monitor. Center the result without stretching the glyphs.
static void studio_frame(const uint32_t *pixels,int w,int h,int crop,uint32_t *dest) {
    double fit=crop?1.:fmin(1.,fmin(400./w,225./h));
    int tw=fmin(400,fmax(1,round(w*fit))),th=fmin(225,fmax(1,round(h*fit)));
    if(tw!=400 || th!=225) for(int i=0;i<400*225;i++) dest[i]=scene.background;
    thumbnail(pixels,w,h,crop,dest+(225-th)/2*400+(400-tw)/2,tw,th,400);
}

static int read_studio(const char *file,double elapsed,int *crop) {
    FILE *f=fopen(file,"r");
    if(!f) return 0;
    char line[256];
    int previous=scene.shape;
    double gust=scene.gust_at;
    int ok=fgets(line,sizeof line,f) && line[1]==' ' && parse_at(line+2,elapsed);
    if(ok) *crop=line[0]=='1';
    if(ok && is_nature(scene.shape) && scene.motion){
        double phase=scene.motion_offset+elapsed*scene.motion_speed*.01;
        if(scene.shape==previous && phase-gust<3.7) scene.gust_at=gust;
        else if(scene.gust_at==-1) scene.gust_at=phase;
    }
    fclose(f);
    return ok;
}

// Legacy hosts still use a single BMP per request.
static int preview(const char *dir,const char *settings,int width,int height,int crop,double motion,double snow) {
    if(width<1 || height<1 || width>32768 || height>32768 ||
       chdir(dir) || !parse(settings) || !isfinite(motion) || motion<0 || motion>1e8 ||
       !isfinite(snow) || snow<0 || snow>1e8) return 1;
    double scale=fmin(1.,sqrt(1920.*1080/(width*height)));
    int w=fmax(1,width*scale),h=fmax(1,height*scale);
    double fit=crop?1.:fmin(1.,fmin(400./w,225./h));
    int tw=fmin(400,fmax(1,round(w*fit))),th=fmin(225,fmax(1,round(h*fit)));
    uint32_t *pixels=malloc(w*h*sizeof(*pixels));
    if(!pixels) return 1;
    scene.motion_offset=motion;
    scene.snow_offset=snow;
    draw(pixels,w,h,0,NULL);

    // Top-down 32-bit BMP. The target platform is little-endian x86_64.
    uint32_t header[]={54+tw*th*4,0,54,40,tw,-th,0x200001,0,tw*th*4,0,0,0,0};
    const char *runtime=getenv("XDG_RUNTIME_DIR");
    char path[4096];
    if(!runtime || snprintf(path,sizeof path,"%s/asciispace-XXXXXX.bmp",runtime)>=(int)sizeof path) {
        free(pixels);
        return 1;
    }
    int fd=mkstemps(path,4);
    if(fd<0) {free(pixels);return 1;}
    FILE *f=fdopen(fd,"wb");
    if(!f) {close(fd);unlink(path);free(pixels);return 1;}
    fwrite("BM",1,2,f);
    fwrite(header,sizeof header,1,f);
    uint32_t thumb[400*225];
    thumbnail(pixels,w,h,crop,thumb,tw,th,tw);
    fwrite(thumb,sizeof(*thumb),tw*th,f);
    free(pixels);
    int failed=ferror(f);
    if(fclose(f) || failed){unlink(path);return 1;}
    puts(path);
    return 0;
}
