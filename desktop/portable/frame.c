#include "input.h"
#include "thumbnail.h"

// Only the single preview worker enters this renderer. Each request is a
// complete snapshot, so a paused preview and its export share the same pose.
int wall_frame(uint32_t *dst,int width,int crop,const char *encoded,WallPhoto photo,double time,int64_t utc) {
    if((width!=800 && width!=1920 && width!=3840) || !dst ||
       !isfinite(time) || time<0 || time>1e8 || !load_model(encoded,photo)) return 0;
    int w=width==800 ? 1920 : width,h=w*9/16;
    uint32_t *full=width==800 ? malloc((size_t)w*h*4) : dst;
    if(!full) return 0;
    local_hamster=(struct hamster){0};
    draw_at(full,w,h,time,NULL,utc);
    if(width==800){
        thumbnail(full,w,h,crop,dst,800,450,800);
        free(full);
    }
    return 1;
}
