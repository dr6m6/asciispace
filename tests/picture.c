#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include "render.h"

enum { W=1920,H=1080 };
static uint32_t pixels[W*H];
static void fixture(int w,int h,int legacy){
    FILE *f=fopen("image.gray","wb");
    assert(f);
    if(!legacy) fprintf(f,"P5\n%d %d\n255\n",w,h);
    for(int y=0;y<h;y++) for(int x=0;x<w;x++){
        int white=!legacy || (x>=55 && x<265 && y>=20 && y<99);
        fputc(white?255:0,f);
    }
    assert(!fclose(f));
}

int main(void){
    char dir[]="build/picture.XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    fixture(1280,720,0);
    assert(parse("6 2 100 0 0 0 100 30 000000 3 ff0000 0000ff"));
    assert(!animated());
    assert(!parse("6 2 201 0 0 0 100 30 000000 3 ff0000 0000ff"));
    assert(!parse("6 2 100 0 0 0 100 30 000000 5 ff0000 0000ff"));
    unsigned previous=0;
    for(int d=1;d<=4;d++){
        scene.detail=d;
        scene.size=100;
        draw(pixels,W,H,0,NULL);
        unsigned red=0,transitions=0;
        for(int i=0;i<W*H;i++){
            assert(pixels[i]==0xff0000 || pixels[i]==0x000069);
            red+=pixels[i]==0xff0000;
            if(i%W && pixels[i]!=pixels[i-1]) transitions++;
        }
        assert(red && transitions!=previous);
        previous=transitions;
        scene.size=50;
        draw(pixels,W,H,0,NULL);
        assert(!pixels[H/2*W+W/4-1] && pixels[H/2*W+W/4]);
        for(int size=25;size<=200;size+=25){
            scene.size=size;
            scene.breathe=1;
            draw(pixels,641,359,1.9,NULL);
            draw(pixels,359,641,5.7,NULL);
            scene.breathe=0;
        }
    }
    fixture(360,720,0);
    assert(parse("6 1 100 0 0 0 100 30 000000 3 ff0000 0000ff"));
    draw(pixels,W,H,0,NULL);
    assert(!pixels[689] && pixels[690] && pixels[1229] && !pixels[1230]);
    fixture(COLS,ROWS,1);
    assert(parse("6 1 100 0 0 0 100 30 000000"));
    draw(pixels,W,H,0,NULL);
    assert(pixels[W*H/2] && pixels[W*H/2+W-1]);
    assert(!unlink("image.gray"));
    assert(!chdir("../..") && !rmdir(dir));
    puts("ok: image bounds, colors, detail levels and legacy imports");
}
