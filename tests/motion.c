#include <assert.h>
#include <stdlib.h>
#include "render.h"

enum { W=1280,H=720 };
static uint32_t first[W*H],second[W*H];

static int span(const uint32_t *pixels) {
    int left=W,right=0;
    for(int i=0;i<W*H;i++) if(pixels[i]){
        if(i%W<left) left=i%W;
        if(i%W>right) right=i%W;
    }
    return right-left;
}

static void check_jupiter(void) {
    // Independent JPL Horizons projections for the two Hubble exposures
    // on 2015-01-24. Coordinates in equatorial radii, +y south.
    struct system_view early=observe(1422057600.+388*60);
    struct system_view late=observe(1422057600.+430*60);
    const double xy[4][4]={
        {.365,-.025,.974,-.025},{-1.449,.028,-.972,.025},
        {0},{-.929,-.151,-.637,-.150}
    };
    for(int i=0;i<4;i++){
        struct moon a=early.moons[i],b=late.moons[i];
        if(i==2){
            assert(a.pos.x < -14 && b.pos.x < -14 && !a.casts && !b.casts);
            continue;
        }
        assert(hypot(a.pos.x-xy[i][0],a.pos.y-xy[i][1])<.015);
        assert(hypot(b.pos.x-xy[i][2],b.pos.y-xy[i][3])<.015);
        assert(a.casts && a.pos.z>0 && b.pos.z>0);
        assert(b.casts==(i!=0));
    }
    assert(fabs(early.moons[0].shadow.x-.614)<.015);
    assert(fabs(late.moons[1].shadow.x+.550)<.015);
    assert(fabs(late.moons[3].shadow.x-.610)<.015);
    const time_t utc=1422083400;
    assert(parse("25 5 100 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 121 0 0 65 0 1 220 FFFFFF FFFFFF"));
    assert(animated() && frame_rate()==1);
    draw_at(first,W,H,0,NULL,utc);
    for(int i=0;i<W*H;i++){
        unsigned pixel=first[i];
        assert(pixel==(pixel&255)*0x10101);
    }
    scene.motion=1;
    scene.motion_speed=200;
    draw_at(second,W,H,500,NULL,utc);
    assert(!memcmp(first,second,sizeof first));
    draw_at(second,W,H,0,NULL,utc+3600);
    assert(memcmp(first,second,sizeof first));
    // A one-hour advance is the same pose regardless of rendering uptime.
    assert(parse("25 5 100 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 121 0 0 65 0 1 220 FFFFFF FFFFFF 3600 42 1422083400"));
    assert(orbit_time(42)==utc && orbit_time(43)==utc+3600 && frame_rate()==30);
    draw_at(first,W,H,120,NULL,orbit_time(43));
    assert(!memcmp(first,second,sizeof first));
    scene.fps=15;
    assert(frame_rate()==15);
    scene.orbit_rate=60;
    assert(orbit_time(102)==utc+3600 && frame_rate()==4);
    scene.snow=44;
    assert(frame_rate()==15 && orbit_time(42.15)==utc && orbit_time(42.25)==utc+15);
    assert(!parse("25 5 100 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 121 0 0 65 0 1 220 FFFFFF FFFFFF 3601 42 1422083400"));
    assert(!parse("25 5 100 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 121 0 0 65 0 1 220 FFFFFF FFFFFF 60 nan 1422083400"));
    assert(parse("25 5 100 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 121 0 0 65 0 1 220 FFFFFF FFFFFF"));
    assert(!scene.orbit_rate && frame_rate()==1);
    // Previous camera values must produce the same wide framing.
    draw_at(first,W,H,0,NULL,utc);
    assert(parse("25 5 100 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 121 0 0 65 1 1 220 FFFFFF FFFFFF"));
    draw_at(second,W,H,0,NULL,utc);
    assert(!memcmp(first,second,sizeof first));
    draw_at(first,W,H,0,NULL,utc);
    scene.moon_color[1]=scene.moon_color[2]=0;
    draw_at(second,W,H,0,NULL,utc);
    int red=0;
    for(int i=0;i<W*H;i++) red+=(second[i]>>16)>(second[i]&255);
    assert(red>10);
    scene.moons=0;
    draw_at(second,W,H,0,NULL,utc);
    assert(memcmp(first,second,sizeof first));

    // The sky fills the corners and stays fixed when the globe shrinks.
    scene.star_color[0]=scene.star_color[2]=0;
    scene.size=50;
    draw_at(first,W,H,0,NULL,utc);
    scene.size=25;
    draw_at(second,W,H,0,NULL,utc);
    int corners[4]={0};
    for(int y=0;y<H;y++) for(int x=0;x<W;x++){
        if((x>=W/4 && x<W*3/4) || (y>=H/4 && y<H*3/4)) continue;
        int i=y*W+x;
        assert(first[i]==second[i] && !(first[i]&0xff00ff));
        if(first[i]) corners[2*(y>H/2)+(x>W/2)]++;
    }
    for(int i=0;i<4;i++) assert(corners[i]>0);
    scene.stars=0;
    draw_at(first,W,H,0,NULL,utc);
    assert(span(first)<W/3);
    struct frame_cache cache={0};
    scene.snow=44;
    assert(frame_rate()==120);
    for(int i=0;i<4;i++){
        time_t instant=utc+3600*(i/2);
        draw_at(first,W,H,i*.3,&cache,instant);
        draw_at(second,W,H,i*.3,NULL,instant);
        assert(cache.valid && cache.utc==instant && !memcmp(first,second,sizeof first));
    }
    assert(parse("25 4 25 0 0 0 100 24 05070f 1 fedea5 a15549 ffffff 100 0 1 100 1 1 0 fedea5 ffffff"));
    // At 720p and 25% scale the wide view still needs a visible globe
    // between the four central coarse glyphs.
    struct jupiter wide=jupiter_at(utc,1,12);
    assert(wide.radius>hypot(6,9) && wide.min_moon<1);
    assert(fabs(wide.view.moons[2].pos.x)<5);
    draw_at(second,W,H,0,NULL,utc);
    int warm=0;
    for(int y=H/2-24;y<H/2+24;y++) for(int x=W/2-24;x<W/2+24;x++){
        unsigned pixel=second[y*W+x];
        warm+=(pixel>>16)>100 && (pixel>>16)>(pixel&255);
    }
    assert(warm>10);
    assert(!parse("25 4 100 0 0 0 100 24 05070f 2 fedea5 a15549 ffffff 100 0 1 100 0 2 0 FFFFFF FFFFFF"));
    assert(!parse("25 4 100 0 0 0 100 24 05070f 2 fedea5 a15549 ffffff 100 0 1 100 0 1 601 FFFFFF FFFFFF"));
}

static void check_space_edges(void){
    // At 32% scale the old 320 x 200 frame ended 115 pixels above and
    // below the centre. Both beams should continue into the empty sky.
    assert(parse("32 5 32 0 0 0 80 24 000000 4 ACFFFF 2479FF FFFFFF 91 0 1 100 1 1 0 CE7CFF ACFFFF 100 100 100"));
    draw(first,W,H,2.4,NULL);
    for(int sign=-1;sign<=1;sign+=2){
        int lit=0;
        for(int y=120;y<156;y++) for(int x=-40;x<40;x++)
            lit+=first[(H/2+sign*y)*W+W/2+x]!=0;
        assert(lit>0);
    }
    // The comet's curved dust fan can extend past the old right edge
    // even with the straight ion tail turned off.
    assert(parse("28 5 32 0 0 0 80 24 000000 4 83DCFF 1183AC FFFFFF 100 0 1 100 1 1 0 FFDFA7 83DCFF 200 0 100"));
    draw(first,W,H,2.4,NULL);
    int lit=0;
    for(int y=0;y<H;y++) for(int x=W/2+220;x<W;x++) lit+=first[y*W+x]!=0;
    assert(lit>0);
}
static void check_hamster(void){
    assert(parse("35 2 100 0 0 0 100 60 07080C 4 FFF2D6 FFAE52 FEFEFE 100 0 1 100 1 16752007"));
    assert(scene.interact && !scene.stars && frame_rate()==30);
    assert(!parse("35 2 100 0 0 0 100 60 07080C 4 FFF2D6 FFAE52 FEFEFE 100 0 1 100 2 1"));
    struct hamster p={0};
    ham_advance(&p,W,H,0,10);
    ham_pointer(&p,930,200,10);
    ham_button(&p,1,1,10);
    ham_advance(&p,W,H,.10,10.10);
    assert(!p.following);
    ham_button(&p,1,0,10.11);
    ham_advance(&p,W,H,.25,10.25);
    assert(!p.following && p.x==W*.43);
    ham_button(&p,1,1,11);
    ham_advance(&p,W,H,3,14);
    assert(p.following && hypot(p.x-930,p.y-200)<3);
    ham_pointer(&p,260,510,14);
    ham_advance(&p,W,H,7,18);
    assert(hypot(p.x-260,p.y-510)<3);
    ham_button(&p,1,0,18);
    ham_button(&p,0,1,18);
    ham_pointer(&p,280,510,18.1);
    ham_advance(&p,W,H,7.003,18.3);
    assert(p.left && !p.following && p.pet>.9);
    ham_release(&p);
    ham_advance(&p,W,H,9,20);
    assert(!p.left && p.pet<.01);
    struct hamster old={0},later={0};
    ham_advance(&old,W,H,35,100);
    ham_advance(&later,W,H,39,104);
    assert(hypot(old.x-later.x,old.y-later.y)>10);
    assert(!parse("35 2 100 0 0 0 100 60 07080C 4 FFF2D6 FFAE52 FEFEFE 100 0 1 100 1 16752007 2"));
    for(int id=HAMSTER;id<=PENGUIN;id++){
        scene.shape=id;
        struct frame_cache cache={0};
        for(int i=0;i<32;i++){
            scene.snow=i>8 && i<28?MAX_FLAKES:0;
            scene.season=i%4+1;
            scene.tracks=i<29;
            draw(first,W,H,i*.17,&cache);
            draw(second,W,H,i*.17,NULL);
            assert(!memcmp(first,second,sizeof first));
            if(i==8) assert(cache.patches.count>0);
            if(!scene.tracks) assert(!cache.patches.count);
        }
    }
}
static void check_turns(void){
    assert(parse("36 2 100 0 0 0 100 60 07080C 4 E6DCFA A1A6C4 FFFFFF 100 0 1 100 1 16752007 1"));
    for(int id=HAMSTER;id<=PENGUIN;id++){
        scene.shape=id;
        struct hamster p={0};
        ham_advance(&p,W,H,0,10);
        ham_button(&p,1,1,10);
        // Full revolutions in both directions across the atan2 seam.
        for(int direction=-1;direction<=1;direction+=2){
            double angle=p.angle;
            for(int i=1;i<=200;i++){
                double target=angle+direction*2*M_PI*i/170;
                ham_pointer(&p,p.x+125*cos(target),p.y+125*sin(target),11+p.last);
                double previous=p.angle,rate=p.turn_rate;
                ham_advance(&p,W,H,p.last+1./60,11+p.last);
                assert(fabs(p.angle-previous)<=4.21/60);
                assert(fabs(p.turn_rate-rate)<=28.01/60);
                assert(fabs(p.head-p.angle)<.65);
                if(fabs(p.turn_rate)>.06) assert(pet_fps(&p)==60);
            }
            assert((p.angle-angle)*direction>2*M_PI);
        }
        // A target wobbling on the opposite bearing must not reverse the turn.
        p.speed=p.turn_rate=0;p.x=W/2;p.y=H/2;
        double target=p.angle+M_PI;
        for(int i=0;i<16;i++){
            double a=target+(i%2?.02:-.02);
            ham_pointer(&p,p.x+200*cos(a),p.y+200*sin(a),11+p.last);
            ham_advance(&p,W,H,p.last+1./60,11+p.last);
            assert(p.turn_rate>0 && pet_fps(&p)==60);
        }
    }
}

static void check_architecture(void) {
    const char *clock="49 0 100 0 0 0 100 30 03080F 3 92DCFF 3274AF FFED87 100 0 1 100";
    char line[180];
    const char *invalid[]={"2 1215 18","0 1440 18","1 0 37","1 -1 0"};
    for (unsigned i=0;i<sizeof invalid/sizeof *invalid;i++) {
        snprintf(line,sizeof line,"%s %s FF513E FFDF93 100 100",clock,invalid[i]);
        assert(!parse(line));
    }
    snprintf(line,sizeof line,"%s 0 1215 0 FF513E FFDF93 100 100",clock);
    for (int id=LIGHTHOUSE;id<=CITY;id++) {
        assert(parse(line) && scene.minutes==1215 && !scene.birds && !scene.day_cycle);
        scene.shape=id;
        draw(first,W,H,1.3,NULL);
        scene.birds=18;
        draw(second,W,H,1.3,NULL);
        assert(memcmp(first,second,sizeof first));
        scene.birds=0;
        scene.minutes=720;
        draw(second,W,H,1.3,NULL);
        assert(memcmp(first,second,sizeof first));
        scene.minutes=1215;
        scene.day_cycle=1;
        draw(second,W,H,1.3,NULL);
        assert(memcmp(first,second,sizeof first));
    }
}

// Compare glyph intensities in the affected region before rounding to characters.
static void check_willow_step(double time,int left,int top,int right,int bottom){
    static float previous[CELLS];
    memcpy(previous,plant,sizeof previous);
    draw(first,W,H,time,NULL);
    double change=0,light=0;
    for(int y=top;y<bottom;y++) for(int x=left;x<right;x++){
        int p=y*NC+x;
        change+=fabs(plant[p]-previous[p]);
        light+=previous[p];
    }
    assert(change>0 && change<.1*light);
}

static void check_nature(void){
    const char *willow="44 0 100 0 0 0 100 60 000000 3 69E5B7 AFF699 FEFEFE 100 0 1 100";
    const char *bad[]={"2 32 120 B9D8BD FFED87 100 100","1 101 120 B9D8BD FFED87 100 100",
        "1 32 601 B9D8BD FFED87 100 100","1 32 120 B9D8BD FFED87 24 100",
        "1 32 120 B9D8BD FFED87 100 166","1 32 120 B9D8BD FFED87 100 nan"};
    char buf[192];
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        snprintf(buf,sizeof buf,"%s %s",willow,bad[i]);
        assert(!parse(buf));
    }
    snprintf(buf,sizeof buf,"%s 0 100 0 B9D8BD FFED87 100 100",willow);
    // At a fixed instant, one length step should stretch the same shoots.
    assert(parse(buf));
    scene.controls[1]=.25;
    draw(first,W,H,1.5,NULL);
    for(int length=26;length<=150;length++){
        scene.controls[1]=length*.01;
        check_willow_step(1.5,0,0,NC,NR);
    }
    // At 64% wind the middle tip crosses its root twice between 2 and 3 s.
    // The hanging shoots should sway through both crossings without flipping.
    scene.controls[0]=.64;
    scene.controls[1]=1;
    draw(first,W,H,2,NULL);
    for(int frame=1;frame<=30;frame++)
        check_willow_step(2+frame/30.,160,16,208,48);
    for(int id=WILLOW;id<=WHEAT;id++){
        assert(parse(buf) && !scene.interact && !scene.stars && frame_rate()==24);
        scene.shape=id;
        draw(first,W,H,1.5,NULL);
        // No fireflies or snow. The water still reflects the moving plants.
        int water=W*(H*4/5),lit=0;
        for(int p=water;p<W*H;p++) lit+=first[p]!=0;
        assert(lit>200);
        draw(second,W,H,2,NULL);
        assert(memcmp(first+water,second+water,(W*H-water)*sizeof *first));
        for(int k=0;k<3;k++){
            scene.controls[k]=.5;
            draw(second,W,H,1.5,NULL);
            assert(memcmp(first,second,sizeof first));
            scene.controls[k]=1;
        }
        scene.gust_at=0;
        draw(second,W,H,1.5,NULL);
        assert(memcmp(first,second,sizeof first));
    }
    // With no cursor the fireflies still reach the screen edges at 25%.
    // Their positions away from the plant stay put as the drawing grows.
    assert(parse(buf));
    scene.size=25;
    scene.fireflies=120;
    draw(first,W,H,2,NULL);
    scene.size=100;
    draw(second,W,H,2,NULL);
    int edges[4]={0};
    for(int y=0;y<H/2;y++) for(int x=0;x<W;x++){
        int p=y*W+x;
        if(x<W/12 || x>=W-W/12){
            assert(first[p]==second[p]);
            edges[x>W/2]+=first[p]!=0;
        }
        if(y<H/12) edges[2]+=first[p]!=0;
    }
    for(int p=W*(H-H/12);p<W*H;p++) edges[3]+=first[p]!=0;
    for(int i=0;i<4;i++) assert(edges[i]>20);

    // Ignore entry, short jitter, vertical motion and a jump after a pause.
    struct nature_wind s={0};
    wind_pointer(&s,960,540,350,170,0);
    wind_pointer(&s,960,540,357,170,.02);
    wind_pointer(&s,960,540,357,340,.04);
    wind_pointer(&s,960,540,300,180,.2);
    assert(!s.distance);
    wind_input=&s;
    plant_zoom=1;breeze=1;plant_time=0;
    update_wind();
    // At 25% speed the simulation step is below 15 ms. The branches must
    // still see delayed wind instead of losing the entire history.
    for(int i=1;i<=38;i++){
        wind_pointer(&s,960,540,300+i*9,180,.2+i/24.);
        plant_time=i/96.;
        update_wind();
        assert(fabs(wind(460))<=wind_limit);
    }
    assert(s.used>10 && air_at(460,plant_time-.13)>wind_target(460,plant_time-.13,0)+.1);
    wind_leave(&s);
    assert(!s.tracking && !s.travel);
    for(int i=0;i<100;i++){plant_time+=.04;update_wind();}
    assert(fabs(sample_wind(response,460))<.001);
    wind_input=NULL;
}

static void check_reef(void){
    char line[256];
    for(int shape=MANTA;shape<SHAPE_COUNT;shape++){
        if(!is_reef(shape)) continue;
        snprintf(line,sizeof line,"%d 2 100 0 0 0 100 60 020912 4 83A6BF 1D3853 FEFEFE 112 0 1 100 24 100 135 C6F4F2 276578 100 100 100",shape);
        assert(parse(line) && frame_rate()==24 && scene.shoal==24 && scene.route==100);
        draw(first,W,H,1.25,NULL);
        draw(second,W,H,13.25,NULL);
        assert(!memcmp(first,second,sizeof first));
        for(int k=0;k<6;k++){
            assert(parse(line));
            if(k<3) scene.controls[k]=0;
            if(k==3) scene.shoal=0;
            if(k==4) scene.stars=0;
            if(k==5) scene.route=45;
            draw(second,W,H,1.25,NULL);
            assert(memcmp(first,second,sizeof first));
        }
        scene.motion=0;
        scene.snow=MAX_FLAKES;
        struct frame_cache cache={0};
        draw(first,W,H,0,&cache);
        draw(first,W,H,1,&cache);
        draw(second,W,H,1,NULL);
        assert(!memcmp(first,second,sizeof first));
    }
    assert(!parse("40 2 100 0 0 0 100 60 020912 4 83A6BF 1D3853 FEFEFE 112 0 1 100 49 100 135 C6F4F2 276578 100 100 100"));
}

static void check_models(void){
    // Each control must change the selected scene independently of animation.
    char line[256];
    for(int id=WHIRLPOOL;id<=KOI;id++){
        int count=id==NURSERY ? 4 : 100;
        snprintf(line,sizeof line,"%d 5 100 0 0 0 80 120 000000 4 ABCDEF 765432 FFFFFF 100 0 1 100 7 1 0 FF9372 FFFFFF %d 100 100",id,count);
        assert(parse(line) && frame_rate()==24);
        draw(first,W,H,.8,NULL);
        for(int i=0;i<3;i++){
            assert(parse(line));
            if(id==NURSERY && i==0) scene.planet_count=1;
            else scene.controls[i]=0;
            draw(second,W,H,.8,NULL);
            assert(memcmp(first,second,sizeof first));
        }
        // A missing field and zero must both match the original projection.
        char effect[272];
        snprintf(effect,sizeof effect,"%s 101",line);
        assert(!parse(effect));
        snprintf(effect,sizeof effect,"%s 100",line);
        if(id==KOI){
            assert(!parse(effect));
        } else {
            assert(parse(effect) && scene.color_wave==1);
            draw(second,W,H,.8,NULL);
            assert(memcmp(first,second,sizeof first));
            snprintf(effect,sizeof effect,"%s 0",line);
            assert(parse(effect) && scene.color_wave==0);
            draw(second,W,H,.8,NULL);
            assert(!memcmp(first,second,sizeof first));
            snprintf(effect,sizeof effect,"%s 50",line);
            assert(parse(effect) && scene.color_wave==.5);
            draw(second,W,H,.8,NULL);
            assert(memcmp(first,second,sizeof first));
        }
        scene.motion=0;
        assert(!animated());
        scene.stars=MAX_STARS;
        scene.snow=MAX_FLAKES;
        scene.season=LEAVES;
        struct frame_cache cache={0};
        assert(animated());
        draw(first,W,H,.8,&cache);
        draw(first,W,H,1.3,&cache);
        draw(second,W,H,1.3,NULL);
        assert(!memcmp(first,second,sizeof first));
    }
    // The outer planet clears the projected disk at the maximum tilt.
    assert(parse("27 5 100 0 0 0 80 120 000000 4 ABCDEF 765432 FFFFFF 100 0 1 100 7 1 0 FF9372 FFFFFF 4 100 200"));
    double tint;
    assert(projection(.341*117*.65,.94*117*.65,M_PI/2-7.5,&tint)>1);
    assert(!parse("27 5 100 0 0 0 80 120 000000 4 ABCDEF 765432 FFFFFF 100 0 1 100 7 1 0 FF9372 FFFFFF 5 100 100"));
    assert(!parse("26 5 100 0 0 0 80 120 000000 4 ABCDEF 765432 FFFFFF 100 0 1 100 7 1 0 FF9372 FFFFFF 100 nan 100"));
}
static void check_seasons(void){
    struct frame_cache cache={0};
    assert(!parse("1 1 100 5 0 240 80 24 000000"));
    assert(parse("1 1 100 0 0 240 80 24 000000"));
    for(int id=1;id<=LEAVES;id++){
        scene.season=id;
        cache.valid=0;
        draw(first,W,H,.1,&cache);
        draw(second,W,H,.8,NULL);
        assert(memcmp(first,second,sizeof first));
        draw(first,W,H,.8,&cache);
        assert(!memcmp(first,second,sizeof first));
        draw(first,43,35,3,NULL);
    }
}

static void check_stars(void) {
    const time_t utc=1700000000;
    struct frame_cache cache={0};
    assert(!parse("25 5 38 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 84 0 1 89 8 1 276 FFFFFF FFFFFF"));
    assert(parse("25 5 38 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 84 0 1 89 7 1 276 FFFFFF FFFFFF"));
    assert(moving_stars() && frame_rate()==30);
    scene.stars=0;
    assert(!moving_stars() && frame_rate()==1);
    scene.stars=MAX_STARS;
    scene.moons=0;
    // Even the lower dots of bright drifting glyphs stay behind the globe.
    scene.star_color[0]=scene.star_color[2]=0;
    draw_at(first,W,H,3,NULL,utc);
    for(int y=0;y<H;y++) for(int x=0;x<W;x++){
        double u=x-W*.5,v=y-H*.5;
        double a=cos(.37)*u-sin(.37)*v,b=sin(.37)*u+cos(.37)*v;
        if(sq(a)+sq(b/.935)<sq(24*4*.38)){
            unsigned pixel=first[y*W+x];
            assert(pixel==(pixel&255)*0x10101);
        }
    }
    scene.star_color[0]=scene.star_color[2]=255;
    for(int flags=1;flags<=7;flags+=2){
        scene.sky_flags=flags;
        assert(frame_rate()==(flags&DRIFT ? 30 : flags&TWINKLE ? 12 : 1));
        draw_at(first,W,H,0,NULL,utc);
        draw_at(second,W,H,3,NULL,utc);
        int shifted=0,changed=0;
        for(int i=0;i<W*H;i++){
            shifted+=!!first[i]!=!!second[i];
            changed+=first[i]!=second[i];
        }
        assert((changed>0)==moving_stars());
        assert((shifted>0)==!!(flags&DRIFT));
        // At maximum density check that overlapping snow and stars leave no trails.
        scene.snow=MAX_FLAKES;
        cache.valid=0;
        for(int step=0;step<6;step++){
            double t=step*.18;
            draw_at(first,W,H,t,&cache,utc+step/3);
            draw_at(second,W,H,t,NULL,utc+step/3);
            assert(!memcmp(first,second,sizeof first));
        }
        scene.snow=0;
    }
    scene.motion_speed=100;
    draw_at(first,W,H,2,NULL,utc);
    scene.motion_speed=200;
    draw_at(second,W,H,1,NULL,utc);
    assert(!memcmp(first,second,sizeof first));
}

int main(void){
    check_jupiter();
    check_stars();
    check_seasons();
    check_models();
    check_hamster();
    check_turns();
    check_reef();
    check_nature();
    check_architecture();
    check_space_edges();
    // Retired zoom flag is accepted but cannot animate a saved still scene.
    assert(parse("1 1 100 1 0 0 75 15 000000 3 ffffff 777777 ffffff 0") && !animated());
    draw(first,W,H,1.9,NULL);
    const char *legacy="1 1 100 0 0 0 75 15 000000 3 ffffff 777777 ffffff 0";
    assert(parse(legacy) && !animated() && !scene.invert && scene.motion_speed==75);
    draw(second,W,H,0,NULL);
    assert(!memcmp(first,second,sizeof first));
    assert(!parse("1 1 100 0 0 0 75 15 000000 3 ffffff 777777 ffffff 0 0 1"));
    assert(!parse("1 1 100 0 0 0 75 15 000000 3 ffffff 777777 ffffff 0 1 2 100"));
    assert(!parse("1 1 100 0 0 0 75 15 000000 3 ffffff 777777 ffffff 0 1 1 0"));
    assert(!parse("1 1 100 0 0 0 0 15 000000 3 ffffff 777777 ffffff 0 1 1 100"));
    assert(!parse("1 1 100 0 0 0 75 15 000000 3 ffffff 777777 ffffff 0 2 1 100"));
    assert(parse("1 1 100 0 0 0 75 15 000000 3 ffffff 777777 ffffff 0 1 1 100"));
    assert(scene.invert && scene.motion && scene.motion_speed==100);
    // A minute at 1% advances the shape, shimmer and flakes by 0.6 seconds.
    assert(parse("1 1 100 1 1 120 1 15 000000 3 ffffff 777777 ffffff 0 0 1 1"));
    draw(first,W,H,60,NULL);
    draw(second,W,H,0,NULL);
    assert(memcmp(first,second,sizeof first));
    assert(parse("1 1 100 1 1 120 100 15 000000 3 ffffff 777777 ffffff 0 0 1 100"));
    draw(second,W,H,.6,NULL);
    assert(!memcmp(first,second,sizeof first));
    assert(parse(legacy));
    int count=0;
    for(int shape=0;shape<SHAPE_COUNT;shape++){
        if(shape==6 || !supported_shape(shape)) continue;
        struct frame_cache cache={0};
        count++;
        scene.shape=shape;
        scene.speed=75;
        scene.motion_speed=100;
        scene.motion=1;
        assert(animated());
        time_t stamp=shape==JUPITER ? 1700000000 : 0;
        draw_at(first,W,H,0,&cache,stamp);
        if(shape==JUPITER) stamp+=3600;
        draw_at(second,W,H,.8,NULL,stamp);
        assert(span(first)>100);
        assert(cache.valid==(shape==JUPITER) && memcmp(first,second,sizeof(first)));
        if(shape==1) assert(span(second)<span(first)*.75);
        if(shape==LUNA || shape==KOI || shape==HELIX || (shape>=WHALE_SHARK && shape<=LIONFISH)){
            draw(second,W,H,shape==LUNA ? 24 : 12,NULL);
            assert(!memcmp(first,second,sizeof first));
            draw(second,W,H,.8,NULL);
        }
        scene.speed=25;
        scene.motion_speed=200;
        draw_at(first,W,H,.4,&cache,stamp);
        assert(!memcmp(first,second,sizeof(first)));
        draw(first,361,641,2,NULL);
        scene.motion=0;
        assert(animated()==(shape==JUPITER));
        draw_at(first,W,H,0,NULL,stamp);
        draw_at(second,W,H,2,NULL,stamp);
        assert(!memcmp(first,second,sizeof(first)));
        // All four grids should re-typeset the same still pose.
        int width=span(first);
        for(int d=1;d<=4;d++){
            scene.detail=d;
            draw_at(second,W,H,0,NULL,stamp);
            int current=span(second);
            assert(current>0 && memcmp(first,second,sizeof first));
            if(shape==LUNA || shape==1) assert(abs(current-width)<30);
            memcpy(first,second,sizeof first);
        }
        scene.detail=3;
    }
    assert(count==46);
    assert(parse("7 3 200 0 0 0 100 24 000000"));
    draw(first,W,H,0,NULL);
    assert(span(first)>100);
    assert(!parse("7 3 201 0 0 0 100 24 000000"));
    // A raised lock-screen moth must move the glyphs and glow together.
    assert(parse("1 3 30 0 0 0 100 24 000000"));
    scene.lift=H/3;
    draw(first,W,H,0,NULL);
    assert(span(first)>0);
    for(int i=W*H/3;i<W*H;i++) assert(!first[i]);
    scene.shape=6;
    scene.motion=1;
    assert(!animated());
    assert(parse("2 1 100 1 1 120 80 15 000000 3 ffffff 777777 ffffff 0 0 1 125"));
    draw(first,W,H,60,NULL);
    assert(parse_at("2 1 100 1 1 120 150 15 000000 3 ffffff 777777 ffffff 0 0 1 50",60));
    draw(second,W,H,60,NULL);
    assert(!memcmp(first,second,sizeof first));
    // A freshly started widget must match an already running desktop,
    // including the independent phases accumulated before a speed edit.
    const char *edited="4 3 30 1 1 147 30 25 000000 4 FFFFFF 777777 FFFFFF 200 1 1 43";
    double anchor=0;
    assert(parse(edited) && parse_clock("clock 5000 42 17",5000,&anchor));
    draw(first,W,H,5007-anchor,NULL);
    scene=(struct scene){0};
    assert(parse(edited) && parse_clock("clock 5000 42 17",5007,&anchor));
    draw(second,W,H,5007-anchor,NULL);
    assert(!memcmp(first,second,sizeof first));
    assert(!parse_clock("clock 5008 0 0",5007,&anchor));
    assert(!parse_clock("clock 5000 nan 1",5007,&anchor));
    assert(slide(0)==0 && slide(.70)==1 && slide(120)==1);
    assert(fabs(slide(.14)-.10)<1e-8 && fabs(slide(.46)-.90)<1e-8);
    for(int i=1;i<=700;i++) assert(slide(i*.001)>slide((i-1)*.001));
    for(int i=1;i<42;i++){
        double t=i/60.;
        assert(set_slide(t,0,345));
        int up=scene.lift,total=0,kernel[2*BLUR_RADIUS+1];
        memcpy(kernel,scene.blur,sizeof kernel);
        assert(set_slide(t,345,0) && scene.lift+up==345);
        for(int j=-BLUR_RADIUS;j<=BLUR_RADIUS;j++){
            total+=scene.blur[BLUR_RADIUS+j];
            assert(scene.blur[BLUR_RADIUS+j]==kernel[BLUR_RADIUS-j]);
        }
        assert(total==256);
    }
    // A one-pixel highlight streaks vertically without bleeding across
    // columns or shifting the background, even at the edge of the frame.
    assert(parse("4 3 30 0 0 147 30 25 112233"));
    assert(set_slide(.25,0,345) && scene.radius>=5);
    uint32_t line[3*17];
    for(int i=0;i<51;i++) line[i]=scene.background;
    line[25]=0xffffff;
    blur_figure(line,3,17,0,0,3,17);
    assert(line[25]<0xffffff && line[25]>line[22] && line[22]>scene.background);
    for(int i=0;i<51;i++) if(i%3!=1 || i<3 || i>=48) assert(line[i]==scene.background);
    draw(first,W,H,1,NULL);
    scene.radius=0;
    draw(second,W,H,1,NULL);
    assert(memcmp(first,second,sizeof first));
    for(int i=0;i<W*H;i++) if(i%W<W/4 || i%W>3*W/4) assert(first[i]==second[i]);
    assert(!set_slide(.70,345,0) && !scene.lift && !scene.radius);
    assert(!set_slide(.25,0,0) && !scene.radius);
    puts("ok: 46 moving scenes, wing span, independent speed, idle frames");
}
