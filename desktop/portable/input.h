// The preview worker and the desktop have separate translation units and
// separate renderer state. Never resolve a picture relative to the process cwd.
#include <stdlib.h>
#include "wall.h"
#include "render.h"

static int load_model(const char *encoded,WallPhoto photo) {
    scene=(struct scene){0};
    if(!encoded || !parse_scene(encoded,0,1)) return 0;
    if(scene.shape!=6) return 1;
    if(!photo.data || photo.w<1 || photo.w>PIC_W || photo.h<1 || photo.h>PIC_H ||
       photo.stride<photo.w*3) return 0;
    static int64_t key;
    if(photo.key && photo.key==key && picture.w==photo.w && picture.h==photo.h) return 1;
    picture.w=photo.w;
    picture.h=photo.h;
    key=photo.key;
    for(int y=0;y<photo.h;y++){
        int pos=y*photo.w;
        memcpy(picture.rgb+pos,photo.data+y*photo.stride,photo.w*3);
        for(int x=0;x<photo.w;x++){
            const unsigned char *p=picture.rgb[pos+x];
            picture.gray[pos+x]=(299*p[0]+587*p[1]+114*p[2]+500)/1000;
        }
    }
    return 1;
}
