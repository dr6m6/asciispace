// One runner per desktop output. The studio and lock screen use their own
// local runner and never listen to the desktop pointer.
struct hamster {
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
    if(p->w!=w || p->h!=h || t<p->last || !scene.motion){
        *p=(struct hamster){.w=w,.h=h,.x=.43*w,.y=.56*h,.angle=-.52,.head=-.52,
            .wait=.6,.last_stroke=-10,.wall=wall};
        // Legacy BMP previews start a fresh process for every frame.
        // Bound startup work without freezing their route after the first lap.
        p->last=t-fmod(t,120.);
    }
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
        double target=rest?p->angle:atan2(dy,dx);
        double turn=remainder(target-p->angle,2*M_PI);
        double delta=ham_limit(turn,-5.7*dt,5.7*dt);
        p->angle+=delta;
        p->head+=ham_limit(remainder(target-p->head,2*M_PI),-9.3*dt,9.3*dt);
        double desired=rest?0:fmin(362*s,sqrt(2500*s*d))*fade(1.25-fabs(turn)*.93);
        p->speed+=ham_limit(desired-p->speed,-1520*s*dt,1040*s*dt);
        double travel=rest?0:fmin(d,p->speed*dt);
        p->x=ham_limit(p->x+cos(p->angle)*travel,margin,w-margin);
        p->y=ham_limit(p->y+sin(p->angle)*travel,margin,h-margin);
        p->step+=travel*(2*M_PI)/(84*s)+fabs(delta)*1.65;
    }
}

struct ham_box {int x,y,w,h;};
struct ham_pose {
    double c,s,head_c,head_s,hip_c,hip_s,reach,wiggle,stretch,breath,blink,sniff,pet;
    double ear[2],foot[4][2];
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
static struct ham_box ham_draw(uint32_t *dst,int w,int h,double time){
    double t=scene.motion?time:0;
    ham_advance(runner,w,h,t,now());
    struct ham_pose a=ham_pose_at(runner,t);
    double s=ham_scale(w,h),cx=runner->x,cy=fmax(102*s,runner->y-scene.lift);
    int level=scene.detail-1,cw=widths[level],ch=heights[level];
    int nx=ceil(102*s/cw),ny=ceil(102*s/ch);
    struct ham_box box={round(cx)-nx*cw,round(cy)-ny*ch,2*nx*cw,2*ny*ch};
    double halo=scene.glow_level*.0037;
    for(int j=-ny;j<ny;j++) for(int i=-nx;i<nx;i++){
        int x0=box.x+(nx+i)*cw,y0=box.y+(ny+j)*ch;
        if(x0<0 || y0<0 || x0+cw>w || y0+ch>h) continue;
        double X=(i+.5)*cw/s,Y=(j+.5)*ch/s;
        if(X*X+Y*Y>102*102) continue;
        int n=0,r=0,g=0,b=0;
        for(int m=0;m<4;m++){
            int ink=ham_sample(&a,X+((m&1)?.25:-.25)*cw/s,Y+((m&2)?.25:-.25)*ch/s);
            if(ink<0) continue;
            n++;r+=ink>>16;g+=(ink>>8)&255;b+=ink&255;
        }
        if(!n) continue;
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
    return box;
}
