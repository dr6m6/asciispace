// One runner per desktop output. The studio and lock screen use their own
// local runner and never listen to the desktop pointer.
// Pets never draw stars, so paw prints reuse the star patch budget.
enum { TRACK_COUNT=20 };
_Static_assert(TRACK_COUNT*36*36<=MAX_STARS*6*8,"track cache capacity");
struct track {double x,y,angle,time;int valid;};
struct hamster {
    struct track tracks[TRACK_COUNT];
    int next_track,species;
    double distance;
    double turn_rate,tail_lag;
    double x,y,angle,head,speed,step,wait,last,pet;
    int w,h,goal;
    double px,py,pressed,stroke,last_stroke,wall;
    int right,left,following;
};
static struct hamster local_hamster;
static struct hamster *runner=&local_hamster;

static double ham_limit(double x,double a,double b){return fmax(a,fmin(b,x));}
static double ham_scale(int w,int h){return fmin(w,h)*scene.size/72000.;}
static void ham_release(struct hamster *p){
    if(p->following || p->left) p->wait=.55;
    p->following=p->left=p->right=0;
    p->stroke=0;
}
static int ham_hit(const struct hamster *p,double x,double y){
    double dx=x-p->x,dy=y-p->y,s=ham_scale(p->w,p->h);
    if(!s) return 0;
    double u=dx*cos(p->angle)+dy*sin(p->angle),v=dy*cos(p->angle)-dx*sin(p->angle);
    return sq(u/(80*s))+sq(v/(53*s))<1;
}
static inline void ham_pointer(struct hamster *p,double x,double y,double time){
    if(p->left && ham_hit(p,x,y) && ham_hit(p,p->px,p->py)){
        p->stroke+=hypot(x-p->px,y-p->py);
        if(p->stroke>6*ham_scale(p->w,p->h)){
            p->last_stroke=time;
            p->stroke=0;
        }
    }
    p->px=x;p->py=y;
}
static inline void ham_button(struct hamster *p,int right,int down,double time){
    if(right){
        if(!down && p->right) ham_release(p);
        if(down && !p->left){p->right=1;p->pressed=time;}
    } else {
        if(!down && p->left) ham_release(p);
        if(down && !p->right && ham_hit(p,p->px,p->py)) p->left=1;
    }
}

// Use the motion clock for gait and a wall clock for the hold threshold.
// No timer, input polling or file writes are needed for a stationary mouse.
static void ham_advance(struct hamster *p,int w,int h,double t,double wall){
    static const double stops[][2]={{.64,.35},{.76,.54},{.58,.72},{.46,.65},{.27,.34},
        {.17,.54},{.37,.72},{.52,.45},{.42,.25},{.26,.40},{.43,.56}};
    const double s=ham_scale(w,h),margin=105*s;
    if(p->species!=scene.shape || p->w!=w || p->h!=h || t<p->last || !scene.motion){
        *p=(struct hamster){.species=scene.shape,.w=w,.h=h,.x=.43*w,.y=.56*h,.angle=-.52,.head=-.52,
            .wait=.6,.last_stroke=-10,.wall=wall};
        // Legacy BMP previews start a fresh process for every frame.
        // Bound startup work without freezing their route after the first lap.
        p->last=t-fmod(t,120.);
    }
    if(!scene.tracks) {p->distance=0;memset(p->tracks,0,sizeof p->tracks);}
    p->following=p->right && wall-p->pressed>=.14;
    const int stroke=wall-p->last_stroke<.42;
    // Slow playback should not make a short stroke imperceptible.
    p->pet+=((double)stroke-p->pet)*(1-exp(-13*fmax(0,wall-p->wall)));
    p->wall=wall;
    double elapsed=fmin(t-p->last,120);
    p->last=t;
    while(elapsed>0){
        double dt=fmin(elapsed,.008);
        elapsed-=dt;
        if(p->left || p->pet>.08) p->wait=.65;
        double tx=p->following?p->px:stops[p->goal][0]*w;
        double ty=p->following?p->py:stops[p->goal][1]*h;
        double dx=ham_limit(tx,margin,w-margin)-p->x,dy=ham_limit(ty,margin,h-margin)-p->y;
        double d=sqrt(dx*dx+dy*dy);
        p->wait=fmax(0,p->wait-dt);
        int rest=(!p->following && p->wait>0) || d<1.6*s;
        if(rest && !p->following && !p->wait){
            p->goal=(p->goal+1)%(sizeof stops/sizeof *stops);
            p->wait=1.24+.49*cos(p->goal*7.9);
        }
        // Stay on the same arc when the target crosses directly behind us.
        double turn=rest?0:remainder(atan2(dy,dx)-p->angle,2*M_PI);
        if(fabs(turn)>M_PI-.28 && turn*p->turn_rate<0 && fabs(p->turn_rate)>.3)
            turn-=copysign(2*M_PI,turn);
        double rate=ham_limit(8*turn,-4.2,4.2);
        p->turn_rate+=ham_limit(rate-p->turn_rate,-28*dt,28*dt);
        double delta=p->turn_rate*dt;
        p->angle+=delta;
        // The head leads but never wraps independently of the spine.
        double lead=ham_limit(.45*turn,-.48,.48);
        p->head+=(p->angle+lead-p->head)*(1-exp(-19*dt));
        p->tail_lag+=(p->turn_rate*5-p->tail_lag)*(1-exp(-8*dt));
        double desired=rest?0:fmin((scene.shape==PENGUIN?180:362)*s,sqrt(2500*s*d))*fade(1.25-fabs(turn)*.93);
        p->speed+=ham_limit(desired-p->speed,-1520*s*dt,1040*s*dt);
        double travel=rest?0:fmin(d,p->speed*dt);
        p->x=ham_limit(p->x+cos(p->angle)*travel,margin,w-margin);
        p->y=ham_limit(p->y+sin(p->angle)*travel,margin,h-margin);
        p->distance+=travel;
        if(scene.tracks && travel>0 && p->distance>=37*s){
            double side=(p->next_track%2?17:-17)*s;
            double cs=cos(p->angle),sn=sin(p->angle);
            p->tracks[p->next_track]=(struct track){p->x-30*s*cs-side*sn,p->y-30*s*sn+side*cs,p->angle,t-elapsed,1};
            p->next_track=(p->next_track+1)%TRACK_COUNT;
            p->distance=0;
        }
        p->step+=travel*(2*M_PI)/(84*s)+fabs(delta)*1.65;
    }
}

struct ham_box {int x,y,w,h;};
struct ham_pose {
    double c,s,head_c,head_s,hip_c,hip_s,reach,wiggle,stretch,breath,blink,sniff,pet;
    double ear[2],foot[4][2];
    double tail[160],width[160],stride,flap;
    unsigned tail_color[160],dark;
    unsigned coat,light,rim,cream,pink,cup,paw;
};
static unsigned ham_blend(unsigned from,unsigned to,int a){
    const unsigned char color[3]={to>>16,to>>8,to};
    return blend(from,color,a);
}
static unsigned ham_color(const unsigned char c[3]){return rgb(c[0],c[1],c[2]);}
static struct ham_pose ham_pose_at(const struct hamster *p,double t){
    double run=fade(p->speed/(325*ham_scale(p->w,p->h))),still=1-run;
    double bend=ham_limit(remainder(p->head-p->angle,2*M_PI),-.55,.55)
        +still*(.16*sin(5*t)+.09*sin(8*t))+.033*run*sin(p->step)+.12*p->pet*sin(7*t);
    double reach=4*run*cos(2*p->step);
    unsigned coat=ham_color(scene.colors[1]),cream=ham_color(scene.colors[0]);
    unsigned pink=scene.custom_sky?ham_color(scene.moon_color):0xff9d87;
    struct ham_pose a={
        .c=cos(p->angle)/(1-.065*p->pet),.s=sin(p->angle)/(1-.065*p->pet),
        .head_c=cos(bend),.head_s=sin(bend),.hip_c=cos(-.27*bend),.hip_s=sin(-.27*bend),
        .wiggle=3*run*sin(p->step),.reach=reach,.stretch=1+reach/135,
        .breath=1+.019*sin(5*t)*still-reach/250,.pet=p->pet,
        .blink=(1-.91*pow(.5+.5*cos(1.7*t+1),195))*(1-p->pet),
        .sniff=still*(sin(30*t)*.65+sin(19*t)*.35),
        .coat=coat,.light=ham_blend(coat,cream,103),.rim=ham_blend(coat,0x310b09,98),
        .cream=cream,.pink=pink,.cup=ham_blend(coat,0x190814,153),.paw=ham_blend(pink,cream,123)
    };
    for(int i=0;i<4;i++){
        int side=(i&1)?1:-1,front=(i&2)?1:-1;
        double phase=p->step+(side*front>0?0:M_PI);
        a.foot[i][0]=front*36+14*run*cos(phase);
        a.foot[i][1]=side*((front>0?39:42)+run*(2.5+3.2*sin(phase)))+(front>0?14*bend:a.wiggle);
        a.ear[i&1]=4+still*1.6*sin(t*11+side);
    }
    if(scene.shape!=HAMSTER){
        a.dark=scene.shape==FOX?pink:ham_blend(coat,0x080918,163);
        a.stride=17*run*sin(p->step);
        a.flap=.42+.31*cos(p->step*.5)+.1*sin(t*3);
        if(scene.shape==PENGUIN){
            double tilt=p->angle+.16*run*sin(p->step);
            a.c=cos(tilt);a.s=sin(tilt);
        } else {
            int cat=scene.shape==CAT,dog=scene.shape==DOG;
            double length=cat?146:dog?104:138;
            double wag=dog?42*sin(t*9):cat?38*sin(t*2):28*sin(t*3);
            for(int i=0;i<160;i++){
                double q=fmin(1,i/length);
                a.tail[i]=a.wiggle+q*(wag+p->tail_lag)+(cat?28*q*sin(q*5-t*2):0);
                double width=cat?10:dog?11-4*q:8+17*sin(M_PI*q);
                a.width[i]=i<=length?width:sqrt(fmax(0,sq(width)-sq(i-length)));
                a.tail_color[i]=q>.8?cream:cat && i%33<13?a.dark:coat;
            }
        }
    }
    return a;
}
static unsigned ham_fur(const struct ham_pose *a,double d){
    return d<.7 ? ham_blend(a->light,a->coat,255*d/.7) : ham_blend(a->coat,a->rim,255*fade((d-.7)/.3));
}
// Inverse local coordinates for the rump, head, ears and paws. Return -1
// for transparent samples so even black ink works on light backgrounds.
static int ham_sample(const struct ham_pose *a,double X,double Y){
    double x=X*a->c+Y*a->s,y=(Y*a->c-X*a->s)*(1-.065*a->pet)/(1+.11*a->pet);
    double dx=x-21-a->reach*.67;
    double u=dx*a->head_c+y*a->head_s,v=y*a->head_c-dx*a->head_s,b=fabs(v);
    if(u> -14){
        if(sq((u-59-a->sniff)/4.1)+sq(b/5.1)<1) return a->pink;
        if(u>49 && u<74 && b>6 && b<42){
            for(int j=0;j<3;j++){
                double f=(u-49)/(22-9*j+2*a->sniff);
                if(f<1 && fabs(b-8-j*3-f*(23+2*a->sniff))<.86) return a->cream;
            }
        }
        double ex=u-a->ear[v>0],ey=b-31;
        double ear=sq(ex/13.5)+sq(ey/11.6);
        if(ear<1){
            if(sq((ex-3)/7.6)+sq(ey/6.7)<1) return a->pink;
            return ear>.73?a->light:a->cup;
        }
        if(a->pet>.58){
            if(fabs(b-20)<6 && fabs(u-39+.085*sq(b-20))<1.7) return 0x190f14;
        } else if(sq((u-39)/6.1)+sq((b-20)/fmax(.2,5.1*a->blink))<1){
            return sq(u-40)+sq(b-18)<3?0xfffdfa:0x120e14;
        }
        if(sq((u-14)/45)+sq(b/43)<1 && u>=-12){
            if((u>16 && b>38-.94*(u-20)+.23*fmax(0,u-39)) ||
               (u>38 && b<11*fade((u-38)/10))) return a->cream;
            return ham_fur(a,sqrt(sq(u-15)+sq(v+3))/54);
        }
    }
    double U=((x+13)*a->hip_c+(y-a->wiggle)*a->hip_s)/a->stretch;
    double V=((y-a->wiggle)*a->hip_c-(x+13)*a->hip_s)/a->breath;
    if(sq((U+6)/54)+sq(V/48)<1){
        if(fabs(U-2+.075*V)<16+.0024*V*V) return a->cream;
        return ham_fur(a,sqrt(sq(U+12)+sq(V+7))/57);
    }
    if(sq((U+59)/7)+sq(V/5.8)<1) return a->paw;
    if(fabs(x)>61 || fabs(y)>64 || fabs(y)<18) return -1;
    {
        int i=(x>0?2:0)+(y>0);
        double fx=x-a->foot[i][0],fy=y-a->foot[i][1];
        if(sq(fx/9)+sq(fy/7)<1) return fx>3?a->paw:a->pink;
        double rx=((i&2)?29:-29)-a->foot[i][0],ry=((i&1)?26:-26)-a->foot[i][1];
        double d=fade((rx*fx+ry*fy)/(rx*rx+ry*ry));
        if(sq(fx-d*rx)+sq(fy-d*ry)<26) return a->paw;
    }
    return -1;
}
static inline int pet_fps(const struct hamster *p){
    // A turn in place is active even when forward speed is zero.
    int limit=30;
    if(fabs(p->turn_rate)>.06) limit=60;
    else if(!scene.snow && !scene.shimmer && p->speed<.01 &&
            (p->wait>.1 || p->following)) limit=12;
    return scene.fps<limit?scene.fps:limit;
}

static void paw_prints(uint32_t *dst,int w,int h,struct patches *patches,double t,double s){
    if(!scene.tracks || !scene.motion) return;
    int size=s>=1.35?2:1, radius=size*9;
    for(int i=0;i<TRACK_COUNT;i++){
        struct track a=runner->tracks[i];
        double fadeout=1-(t-a.time)/3.2;
        if(!a.valid || fadeout<=0) continue;
        int x=round(a.x),y=round(a.y)-scene.lift;
        if(x<radius || y<radius || x+radius>w || y+radius>h) continue;
        save_patch(patches,dst,w,(y-radius)*w+x-radius,2*radius,2*radius);
        double cs=cos(a.angle),sn=sin(a.angle);
        unsigned ink=blend(scene.background,scene.colors[1],185*fadeout);
        int web=scene.shape==PENGUIN;
        unsigned pad=web?(fabs(cs)>fabs(sn)?(cs>0?'>':'<'):(sn>0?'v':'^')):'x';
        glyph(dst,w,h,x-2*size-round(2*size*cs),y-4*size-round(2*size*sn),size,pad,ink);
        for(int j=-1;j<=1;j++){
            double f=j?2:5;
            int u=round(size*(f*cs-4*j*sn)),v=round(size*(f*sn+4*j*cs));
            // The font's period occupies the bottom two rows.
            glyph(dst,w,h,x+u-2*size,y+v-5*size,size,'.',ink);
        }
    }
}

// Top-down pets share the runner, gesture state and glyph shading pass.
static int pet_sample(const struct ham_pose *a,double X,double Y){
    double x=X*a->c+Y*a->s,y=(Y*a->c-X*a->s)*(1-.065*a->pet)/(1+.11*a->pet);
    double b=fabs(y);
    int dog=scene.shape==DOG,fox=scene.shape==FOX,cat=scene.shape==CAT;
    if(scene.shape==PENGUIN){
        if(sq((x-32)/38)+sq(b/39)<1){
            if(x>60 && b<9) return a->pink;
            if(sq(x-51)+sq((b-21)/(.22+.78*a->blink))<19) return 0x080c1a;
            if(sq((x-39)/22)+sq((b-29+.31*(x-39))/9)<1) return a->cream;
            if(x>31 && x<58 && fabs(b-18+sq((x-39)/6)*.6)<2) return 0x6befe4;
            return a->dark;
        }
        if(x>60 && b<(84-x)*.39) return a->pink;
        if(sq((x+8)/57)+sq(b/48)<1)
            return b>40?ham_blend(a->coat,a->cream,30*(b-40)):ham_blend(a->dark,a->coat,70+4*b);
        if(x< -49 && b<(78+x)*.54) return a->coat;
        if(x<20 && x> -55 && fabs(b-37-(20-x)*a->flap)<12*fade((55+x)/32)) return a->light;
        if(sq((x+26-copysign(1,y)*a->stride)/16)+sq((b-39)/10)<1) return a->pink;
        return -1;
    }
    if(x< -200 || b>85) return -1;
    double dx=x-56,u=dx*a->head_c+y*a->head_s,v=fabs(y*a->head_c-dx*a->head_s);
    if(u> -42 && u<60){
        if(cat && u>26 && u<52 && v>9 && v<43){
            for(int i=0;i<3;i++) if(fabs(u-28-(v-9)*(.21+.26*i))<1.1) return a->cream;
        }
        if(dog && sq((u+4)/30)+sq((v-34+.44*u+.28*a->stride)/14)<1) return a->dark;
        if(!dog && v>12 && u> -3-.62*(v-12) && v<43 && u<18-fabs(v-26)*1.75)
            return v<36 && u<9 && v>20 ? (fox?a->light:a->pink) : a->dark;
        if(sq((u-26)/4)+sq((v-17)/(1.3+3.7*a->blink))<1) return 0x15141c;
        if(sq((u-(dog?43:cat?36:53))/(dog?7:4))+sq(v/(dog?9:5))<1)
            return cat?0xff9b96:0x231621;
        if(dog && sq(u-48)+sq(v)<52) return 0xfa8892;
        if(sq((u-4)/35)+sq(v/35)<1){
            if(cat && u> -6 && u<17 && fabs(remainder(v,10))<2.6) return a->dark;
            return ham_blend(a->light,a->coat,7*v);
        }
        if(fox && u>=0 && v<(56-u)*.74) return v<(56-u)*.42?a->coat:a->cream;
        if(dog && sq((u-22)/28)+sq(v/21)<1) return a->cream;
        if(sq((u+11)/22)+sq(v/37)<1) return u> -21 && !fox?a->pink:a->cream;
    }
    double width=dog?42:cat?33:34,dy=y-a->wiggle*fade((18-x)/44);
    double d=fmin(sq((x+30)/50)+sq(dy/width),sq((x-13)/53)+sq(dy/(width-3)));
    if(d<1){
        if(cat && fabs(x+12)<45 && b>10 && b<30 && fabs(remainder(x+12+.25*b,18))<.32*(b-10)) return a->dark;
        if(dog && sq((x-5)/41)+sq(y/23)<1) return a->rim;
        return ham_blend(a->light,a->coat,246*d);
    }
    double leg=x>0?1:-1;
    double foot=x-leg*(47+copysign(1,y)*a->stride);
    if(sq(foot/21)+sq((fabs(dy)-(dog?29:23))/10)<1) return fox?a->dark:foot>3?a->cream:a->coat;
    if(x< -39){
        int i=(int)(-39-x);
        if(i<160 && fabs(y-a->tail[i])<a->width[i]) return a->tail_color[i];
    }
    return -1;
}
static inline void animal_cell(uint32_t *dst,int w,int h,int x0,int y0,int i,int j,
                               int n,int r,int g,int b,double time){
    int level=scene.detail-1,cw=widths[level],ch=heights[level];
    double halo=scene.glow_level*.0037;
    unsigned seed=hash((unsigned)j*4253u+i);
    int index=glyph_index((35*r+55*g+10*b)/(100*n),seed);
    double pulse=scene.shimmer?1+.13*sin(time*2+unit(seed)*6.28):1;
    double fg=1.14*pulse/n;
    unsigned text=ham_blend(scene.background,rgb(r*fg,g*fg,b*fg),n*255/4);
    unsigned glow=ham_blend(scene.background,rgb(r/n,g/n,b/n),n*halo*pulse*255/4);
    // Short legacy scene lines only describe two monochrome passes.
    if(!scene.custom_sky){
        text=blend(scene.background,scene.colors[0],n*255/4);
        glow=blend(scene.background,scene.colors[1],n*halo*pulse*255/4);
    }
    const unsigned char *bits=level==3?tiny[index]:small[index];
    for(int y=0;y<ch;y++) for(int x=0;x<cw;x++){
        int lit=level>=2 && x<3 && y<5 && (bits[y]&(4>>x));
        dst[(y0+y)*w+x0+x]=lit?text:glow;
    }
    if(level<2){
        int size=2-level;
        glyph(dst,w,h,x0+(cw-5*size)/2,y0+(ch-7*size)/2,size," .:-+xoXH8#@"[index],text);
    }
}

static struct ham_box ham_draw(uint32_t *dst,int w,int h,struct patches *patches,double time){
    double t=scene.motion?time:0;
    ham_advance(runner,w,h,t,now());
    struct ham_pose a=ham_pose_at(runner,t);
    double s=ham_scale(w,h),cx=runner->x,cy=fmax(102*s,runner->y-scene.lift);
    int level=scene.detail-1,cw=widths[level],ch=heights[level];
    paw_prints(dst,w,h,patches,t,s);
    int radius=scene.shape==HAMSTER || scene.shape==PENGUIN ? 102 : 207;
    int nx=ceil(radius*s/cw),ny=ceil(radius*s/ch);
    struct ham_box box={round(cx)-nx*cw,round(cy)-ny*ch,2*nx*cw,2*ny*ch};
    for(int j=-ny;j<ny;j++) for(int i=-nx;i<nx;i++){
        int x0=box.x+(nx+i)*cw,y0=box.y+(ny+j)*ch;
        if(x0<0 || y0<0 || x0+cw>w || y0+ch>h) continue;
        double X=(i+.5)*cw/s,Y=(j+.5)*ch/s;
        if(X*X+Y*Y>radius*radius) continue;
        if(radius>102 && (X*a.c+Y*a.s>126 || fabs(Y*a.c-X*a.s)>92)) continue;
        int n=0,r=0,g=0,b=0;
        for(int m=0;m<4;m++){
            int ink=(scene.shape==HAMSTER?ham_sample:pet_sample)(&a,X+((m&1)?.25:-.25)*cw/s,Y+((m&2)?.25:-.25)*ch/s);
            if(ink<0) continue;
            n++;r+=ink>>16;g+=(ink>>8)&255;b+=ink&255;
        }
        if(!n) continue;
        animal_cell(dst,w,h,x0,y0,i,j,n,r,g,b,time);
    }
    return box;
}
