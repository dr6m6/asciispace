#include "orbits.h"

struct jupiter {
    struct system_view view;
    double turn,radius,min_moon;
};

static struct jupiter jupiter_at(double utc,double pitch,double cw) {
    struct system_view view=observe(utc);
    // Keep the globe legible on a coarse grid. Compress only the empty
    // space outside the limb, leaving transits and shadows on the disc.
    double radius=fmax(24,2.6*cw/pitch);
    for(int i=0;i<4;i++){
        struct vec *m=&view.moons[i].pos;
        double d=hypot(m->x,m->y/.935);
        if(d>1){
            double scale=(1+log(d)*.96)/d;
            m->x*=scale;
            m->y*=scale;
        }
    }
    return (struct jupiter){view,fmod(utc/35700,1.)*2*M_PI,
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
    }
    static const double radii[]={.054,.049,.071,.064};
    if(scene.moons && d2<=1) for(int i=0;i<4;i++){
        const struct moon *m=&p->view.moons[i];
        if(m->casts){
            double r=sqrt(sq(x-m->shadow.x)+sq(y-m->shadow.y))/radii[i];
            light*=fade((r-.77)*2.8);
            glow*=fade((r-.8)*2);
        }
    }
    if(scene.moons) for(int i=3;i>=0;i--){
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
            }
        }
        if(d2>1) glow+=.14*exp(-r*r*.6);
    }
    if(!light && glow<.004) return 0;
    light=fade(light*(.85+.30*grain));
    static const char ramp[]="..,:;-=+xoXVAHM8#@";
    cell[0]=light<.061 ? ' ' : ramp[(int)(fade(light+.09*(grain-.5))*(sizeof ramp-2))];
    cell[1]=byte(light*255);
    cell[2]=byte(pow(glow,1.18)*140);
    cell[3]=byte(moon*255);
    return 1;
}

// The field stays in screen coordinates. Brighter stars drift faster.
static void draw_stars(uint32_t *dst,int w,int h,const struct jupiter *p,double cy,double spacing,double t,struct patches *patches) {
    double radius=p ? p->radius*spacing : 1;
    // Mask the full glyph, including the fractional edge of a drifting dot.
    double margin=5/radius;
    const unsigned char *color=scene.custom_sky ? scene.star_color : scene.colors[0];
    for(int i=0;i<scene.stars;i++){
        unsigned seed=4*i+815;
        double light=unit(seed+2);
        double x=floor(unit(seed)*w),y=floor(unit(seed+1)*h);
        if(scene.sky_flags&DRIFT){
            double distance=t*(.7+7.5*sq(light));
            x-=distance;
            y+=distance*.19;
            x-=floor(x/w)*w;
            y-=floor(y/h)*h;
        }
        if(!p){
            if(x<0 || x>=w || y<0 || y>=h || (dst[(int)y*w+(int)x]&0xffffff)!=scene.background) continue;
        } else {
            double u=(x-w*.5)/radius,v=(y-cy)/radius;
            double a=cos(.37)*u-sin(.37)*v,b=sin(.37)*u+cos(.37)*v;
            if(sq(a)+sq(b/.935)<=sq(1+margin/.935)) continue;
            int hidden=0;
            if(scene.moons) for(int m=0;m<4;m++){
                struct vec pos=p->view.moons[m].pos;
                if(sq(a-pos.x)+sq(b-pos.y)<sq(fmax(.08,p->min_moon)+margin)) hidden=1;
            }
            if(hidden) continue;
        }
        double pulse=1;
        if(scene.sky_flags&TWINKLE){
            double phase=unit(seed+3)*2*M_PI;
            pulse=.82+.29*sin(t*(.7+light)+phase)+.12*sin(2.4*t+3*phase);
        }
        unsigned mark=light>.97 ? '+' : light>.92 ? '*' : '.';
        double alpha=(40+165*light*light)*pulse;
        int left=(int)x-2,top=(int)y-3;
        if(!(scene.sky_flags&DRIFT)){
            if(left<0 || top<0 || left+5>w || top+7>h) continue;
            save_patch(patches,dst,w,top*w+left,5,7);
            glyph(dst,w,h,left,top,1,mark,blend(scene.background,color,byte(alpha)));
            continue;
        }
        // Bilinear coverage keeps slow motion smooth below one pixel per frame.
        if(left<0 || top<0 || left+6>w || top+8>h) continue;
        save_patch(patches,dst,w,top*w+left,6,8);
        double fx=x-(int)x,fy=y-(int)y;
        for(int row=0;row<8;row++){
            unsigned a=row ? font[mark][row-1]<<1 : 0,b=row<7 ? font[mark][row]<<1 : 0;
            if(!(a|b)) continue;
            for(int col=0;col<6;col++){
                int bit=32>>col;
                double before=!!(a&bit)*(1-fx)+!!(a&(bit<<1))*fx;
                double after=!!(b&bit)*(1-fx)+!!(b&(bit<<1))*fx;
                double mask=before*fy+after*(1-fy);
                if(mask) dst[(top+row)*w+left+col]=blend(scene.background,color,fmin(255,mask*alpha));
            }
        }
    }
}
