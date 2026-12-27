// Feed the same scene snapshots as the Mac and Windows studio to the renderer.
// Use a repeatable scene clock, independent of the recording machine.
#include "../desktop/portable/input.h"

enum { W=1280, H=720 };
static uint32_t pixels[W*H];

static void cursor(int x,int y) {
    static const char *rows[]={"#","##","#o#","#oo#","#ooo#","#oooo#","#ooooo#","#oooooo#",
        "#ooooooo#","#oooo#####","#oo#oo#","#o#.#oo#","##..#oo#",".....##"};
    for(int j=0;j<14;j++) for(int i=0;rows[j][i];i++){
        if(rows[j][i]=='.') continue;
        for(int v=0;v<3;v++) for(int u=0;u<3;u++)
            pixels[(y+3*j+v)*W+x+3*i+u]=rows[j][i]=='#' ? 0x160e12 : 0xffffff;
    }
}

int main(int argc,char **argv) {
    if(argc!=4 || !load_model(argv[1],(WallPhoto){0}) || !animated()) return 1;
    int count=atoi(argv[2]);
    double period=atof(argv[3]);
    if(count<=0 || period<=0) return 1;
    int guide=is_pet(scene.shape);
    if(guide){
        draw_at(pixels,W,H,0,NULL,0);
        ham_button(runner,1,1,now()-1);
    }
    // Warm up the pet and its trail for three laps before recording.
    for(int i=0;i<(guide?4:1)*count;i++){
        double phase=2*M_PI*i/count;
        int x=W/2+270*sin(phase),y=H/2-145*cos(phase);
        if(guide) ham_pointer(runner,x,y,now());
        // Show Jupiter's moons travelling over six hours around the
        // January 2015 transit, even when the gallery is rebuilt years later.
        time_t utc=scene.shape==JUPITER ? 1422083400-10800+21600LL*i/count : 0;
        draw_at(pixels,W,H,i*period/count,NULL,utc);
        if(guide && i<3*count) continue;
        if(guide) cursor(x,y);
        if(fwrite(pixels,sizeof pixels,1,stdout)!=1) return 1;
    }
    return 0;
}
