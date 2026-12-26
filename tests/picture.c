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

#define PHOTO "6 1 100 0 0 0 100 30 000000 3 ff0000 0000ff ffffff 100 0 0 100"
static void raster(const char *header,const unsigned char *data,size_t size){
    FILE *f=fopen("image.gray","wb");
    assert(f && fputs(header,f)>=0);
    assert(fwrite(data,1,size,f)==size && !fclose(f));
}

static void check_original_colors(void){
    // The first sample is itself a newline. Neither it nor the last blue
    // channel may be lost when reading the header and checking the length.
    const unsigned char color[]={10,171,47,190,56,211};
    const unsigned char gray[]={109,114};
    const unsigned rgb[]={0x0aab2f,0xbe38d3};
    const char *header="P6\n2 1\n255\n";
    raster(header,color,sizeof color-1);
    assert(!parse(PHOTO));
    raster("P6\n1 1\n255\n",color,sizeof color);
    assert(!parse(PHOTO));
    raster("P6\n2 1\n65535\n",color,sizeof color);
    assert(!parse(PHOTO));
    raster(header,color,sizeof color);
    assert(!parse(PHOTO " 3 50 50 2") && !parse(PHOTO " 3 50 50 -1"));
    assert(!parse(PHOTO " 3 50 50 1.5") && !parse(PHOTO " 3 50 50 1 0"));
    assert(parse(PHOTO " 3 50 50") && !scene.original_colors);
    assert(picture.w==2 && picture.h==1 && !memcmp(picture.gray,gray,sizeof gray));
    enum {w=96,h=72};
    uint32_t palette[w*h],still[w*h];
    draw(palette,w,h,0,NULL);
    assert(parse(PHOTO " 3 50 50 0") && !scene.original_colors);
    draw(pixels,w,h,0,NULL);
    assert(!memcmp(palette,pixels,sizeof palette));
    assert(parse(PHOTO " 3 50 50 1\n") && scene.original_colors);
    for(int detail=1;detail<=4;detail++) for(int invert=0;invert<=1;invert++){
        scene.detail=detail;
        scene.invert=invert;
        scene.glow_level=invert?200:100;
        draw(pixels,w,h,0,NULL);
        int letters[2]={0},halos[2]={0};
        for(int i=0;i<w*h;i++){
            int side=i%w>=w/2;
            unsigned ink=rgb[side]^(invert?0xffffff:0);
            unsigned char tint[]={ink>>16,ink>>8,ink};
            unsigned halo=blend(0,tint,invert?210:105);
            assert(pixels[i]==ink || pixels[i]==halo);
            letters[side]+=pixels[i]==ink;
            halos[side]+=pixels[i]==halo;
        }
        assert(letters[0] && letters[1] && halos[0] && halos[1]);
    }
    scene.invert=0;
    scene.glow_level=0;
    scene.framing=IMAGE_CROP;
    for(int side=0;side<=1;side++){
        scene.align_x=side*100;
        draw(pixels,w/2,h,0,NULL);
        int letters=0;
        for(int i=0;i<w*h/2;i++){
            assert(!pixels[i] || pixels[i]==rgb[side]);
            letters+=pixels[i]!=0;
        }
        assert(letters && letters<w*h/2);
    }
    scene.shimmer=1;
    draw(still,w,h,0,NULL);
    draw(pixels,w,h,2.3,NULL);
    assert(memcmp(still,pixels,sizeof still));

    // Old imports use the same palette as an equivalent PPM. Explicitly
    // selecting source colors must never pick up the preceding photograph.
    raster("P5\n2 1\n255\n",gray,sizeof gray);
    assert(parse(PHOTO " 3 50 50"));
    draw(pixels,w,h,0,NULL);
    assert(!memcmp(palette,pixels,sizeof palette));
    assert(parse(PHOTO " 3 50 50 1"));
    draw(pixels,w,h,0,NULL);
    for(int i=0;i<w*h;i++){
        unsigned value=gray[i%w>=w/2];
        assert(pixels[i]==value*0x010101 || pixels[i]==value*105/255*0x010101);
    }
}

static void check_framing(void){
    fixture(360,720,0);
    assert(parse(PHOTO) && scene.framing==IMAGE_FIT && scene.align_x==50 && scene.align_y==50);
    assert(!parse(PHOTO " 4 50 50") && !parse(PHOTO " 2 -1 50") && !parse(PHOTO " 1 0 101"));
    assert(parse(PHOTO " 1 100 50"));
    draw(pixels,W,H,0,NULL);
    assert(!pixels[W-541] && pixels[W-540] && pixels[W-1]);

    // White top quarter, black elsewhere. At full width a crop sees
    // only 28% of this portrait, while stretching retains all four quarters.
    assert(parse(PHOTO " 2 50 0"));
    memset(picture.gray+360*180,0,360*540);
    draw(pixels,W,H,0,NULL);
    assert(pixels[W/2] && pixels[W*H/2] && !pixels[W*H-1]);
    scene.align_y=100;
    draw(pixels,W,H,0,NULL);
    for(int i=0;i<W*H;i++) assert(!pixels[i]);
    scene.framing=IMAGE_STRETCH;
    draw(pixels,W,H,0,NULL);
    assert(pixels[0] && pixels[W-1] && !pixels[W*H/2]);

    // A wide photo on a portrait output must pan horizontally.
    fixture(1280,720,0);
    assert(parse(PHOTO " 2 0 50"));
    for(int i=0;i<720;i++) memset(picture.gray+i*1280+640,0,640);
    draw(pixels,H,W,0,NULL);
    assert(pixels[0] && pixels[H*W-1]);
    scene.align_x=100;
    draw(pixels,H,W,0,NULL);
    assert(!pixels[0] && !pixels[H*W-1]);

    // Non-divisible resolutions and extreme aspect ratios exercise the
    // partial cells, visible span allocation and wide sampling arithmetic.
    for(int axis=0;axis<2;axis++){
        fixture(axis?1280:1,axis?1:720,0);
        assert(parse(PHOTO " 2 100 100"));
        for(int d=1;d<=4;d++) for(int m=IMAGE_CROP;m<=IMAGE_STRETCH;m++){
            scene.detail=d;scene.framing=m;
            for(int pos=0;pos<=100;pos+=50){
                scene.align_x=scene.align_y=pos;
                scene.size=100+pos;
                draw(pixels,641,359,0,NULL);
                for(int i=0;i<641*359;i++) assert(pixels[i]);
            }
        }
    }
}

int main(void){
    char dir[]="build/picture.XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    check_original_colors();
    check_framing();
    fixture(1280,720,0);
    assert(parse("6 2 100 0 0 0 100 30 000000 3 ff0000 0000ff"));
    assert(!animated());
    assert(!parse("6 2 201 0 0 0 100 30 000000 3 ff0000 0000ff"));
    assert(!parse("6 2 100 0 0 0 100 30 000000 5 ff0000 0000ff"));
    assert(parse("6 2 100 0 0 0 100 30 010203 3 ff0000 0000ff 00ff00 100 1 0 100"));
    draw(pixels,W,H,0,NULL);
    for(int i=0;i<W*H;i++) assert(pixels[i]==0x010203);
    memset(picture.gray,0,sizeof picture.gray);
    draw(pixels,W,H,0,NULL);
    for(int i=0;i<W*H;i++) assert(pixels[i]==0xff0000 || pixels[i]==0x01026a);
    assert(parse("6 2 100 0 0 0 100 30 000000 3 ff0000 0000ff"));
    assert(!scene.invert);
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
            draw(pixels,641,359,1.9,NULL);
            draw(pixels,359,641,5.7,NULL);
        }
    }
    // Zero strength removes all glow. Only red text and green snow remain.
    assert(!parse("6 2 100 0 0 20 100 30 000000 3 ff0000 0000ff 00ff00 201"));
    for(int shape=0;shape<SHAPE_COUNT;shape++){
        char text[100];
        snprintf(text,sizeof(text),"%d 2 100 0 0 110 100 30 000000 3 ff0000 0000ff 00ff00 0",shape);
        if(!supported_shape(shape)){assert(!parse(text));continue;}
        assert(parse(text));
        draw(pixels,W,H,0,NULL);
        unsigned snow=0,ink=0;
        for(int i=0;i<W*H;i++){
            assert(!(pixels[i]&255));
            snow+=(pixels[i]&0xff00)!=0;
            ink+=(pixels[i]&0xff0000)!=0;
        }
        assert(snow && ink);
        scene.colors[0][0]=0;
        draw(pixels,W,H,0,NULL);
        for(int i=0;i<W*H;i++){
            assert(!(pixels[i]&0xff00ff));
            snow-=(pixels[i]&0xff00)!=0;
        }
        assert(snow==0);
        scene.snow=0;
        scene.glow_level=200;
        draw(pixels,W,H,0,NULL);
        unsigned peak=0;
        for(int i=0;i<W*H;i++) if((pixels[i]&255)>peak) peak=pixels[i]&255;
        assert(peak>0);
        if(shape==6) assert(peak==210);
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
