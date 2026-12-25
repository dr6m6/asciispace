#include "orbits.h"

// The plugin shares an orbit clock between studio, desktop and lock screen.
// Standalone renders can instead seek by passing elapsed motion seconds.
static double orbit_utc(double elapsed) {
    if(scene.orbit_at){
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC,&ts);
        double dt=ts.tv_sec+ts.tv_nsec*1e-9-scene.orbit_at;
        elapsed=scene.orbit_phase+(scene.motion ? fmax(0,dt)*scene.motion_speed*.01 : 0);
    }
    // Replay the 2015 triple transit from 04:57 to 08:39 UTC in 12 s.
    if(!scene.epoch) return 1422075420.+fmod(elapsed,12.)*1110;
    return scene.epoch+elapsed*1110;
}

struct jupiter {
    struct system_view view;
    double turn,radius,min_moon;
};

static struct jupiter jupiter_at(double utc,double pitch,double cw) {
    struct system_view view=observe(utc);
    // Keep the globe legible on a coarse grid. Compress only the empty
    // space outside the limb, leaving transits and shadows on the disc.
    double radius=fmax(scene.wide ? 24 : 70.2,2.6*cw/pitch);
    if(scene.wide) for(int i=0;i<4;i++){
        struct vec *m=&view.moons[i].pos;
        double d=hypot(m->x,m->y/.935);
        if(d>1){
            double scale=(1+log(d)*.96)/d;
            m->x*=scale;
            m->y*=scale;
        }
    }
    return (struct jupiter){view,fmod((utc-1422081600.)/35700,1.)*2*M_PI,
        radius,1.55*cw/(pitch*radius)};
}

static double clouds(double u,double v) {
    double x=u*(256/M_PI)+768,y=fade(.5+.5*v)*192;
    int i=(int)x,j=fmin(191,(int)y);
    double a=x-i,b=y-j;
    int l=i&511,r=(i+1)&511;
    return ((1-b)*((1-a)*jovian[j][l]+a*jovian[j][r])
             +b*((1-a)*jovian[j+1][l]+a*jovian[j+1][r]))/255;
}

// Jupiter uses a separate halo and a moon mask in the last two channels.
// Project directly at the selected density to keep the little discs moving
// smoothly, even when the globe is only a handful of letters wide.
static int jupiter_cell(const struct jupiter *p,double u,double v,unsigned k,unsigned char cell[4]) {
    const double x=(cos(.37)*u-sin(.37)*v)/p->radius;
    const double y=(sin(.37)*u+cos(.37)*v)/p->radius;
    const double d2=x*x+sq(y/.935);
    const double grain=unit(k+912);
    double light=0,glow=0,moon=0;
    int mark=0;
    if(d2<=1){
        double z=sqrt(1-d2),edge=sqrt(d2)-1;
        double albedo=clouds(atan2(x,z)-p->turn,y/.935+.006*z);
        double illumination=fmax(0,z+x*p->view.sun.x+y*p->view.sun.y);
        light=albedo*(.21+1.02*sqrt(illumination))+.5*exp(edge*63);
        glow=.042+1.25*light+.16*exp(edge*16);
    } else {
        if(d2<6.25){
            double edge=sqrt(d2)-1;
            glow=.32*exp(-edge*10)+.041*exp(-edge*2.5);
        }
        if(unit(k+514)<.006){
            light=.09+sq(sq(grain))*.65;
            mark=grain>.95 ? '+' : grain>.88 ? '*' : '.';
        }
    }
    static const double radii[]={.054,.049,.071,.064};
    for(int i=0;i<4;i++){
        const struct moon *m=&p->view.moons[i];
        if(m->casts && d2<=1){
            double r=sqrt(sq(x-m->shadow.x)+sq(y-m->shadow.y))/radii[i];
            light*=fade((r-.77)*2.8);
            glow*=fade((r-.8)*2);
        }
    }
    for(int i=3;i>=0;i--){
        const struct vec a=p->view.moons[i].pos;
        double radius=fmax(radii[i],p->min_moon);
        if((a.z<0 && d2<=1) || fabs(x-a.x)>3*radius || fabs(y-a.y)>3*radius) continue;
        double r=sqrt(sq(x-a.x)+sq(y-a.y))/radius;
        if(r<1.6){
            light*=fade((r-1)*2);
            glow*=fade((r-1)*2);
            if(r<=1.05){
                moon=fade((1.12-r)*5);
                light=moon*(1.12-.49*r*r);
                glow=1.05*light;
                mark=0;
            }
        }
        if(d2>1) glow+=.14*exp(-r*r*.6);
    }
    if(!light && glow<.004) return 0;
    light=fade(light*(.85+.30*grain));
    static const char ramp[]="..,:;-=+xoXVAHM8#@";
    cell[0]=mark ? mark : light<.061 ? ' ' : ramp[(int)(fade(light+.09*(grain-.5))*(sizeof ramp-2))];
    cell[1]=byte(light*255);
    cell[2]=byte(pow(glow,1.18)*140);
    cell[3]=byte(moon*255);
    return 1;
}
