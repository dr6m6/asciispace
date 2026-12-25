// Position-only adaptation of Astronomy Engine (license in orbits-data.h).
// All vectors use J2000 equatorial axes until projected into the sky plane.
#include "orbits-data.h"

struct vec { double x,y,z; };
static double dot(struct vec a,struct vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static struct vec cross(struct vec a,struct vec b) {
    return (struct vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static struct vec normalized(struct vec a) {
    double r=sqrt(dot(a,a));
    return (struct vec){a.x/r,a.y/r,a.z/r};
}

static double series(vsop_series_t s,double t,int sine) {
    double sum=0;
    for(int i=0;i<s.nterms;i++){
        vsop_term_t term=s.term[i];
        double a=term.phase+t*term.frequency;
        sum+=term.amplitude*(sine ? sin(a) : cos(a));
    }
    return sum;
}

static struct vec planet(double days,int jupiter) {
#define TERMS(a) {sizeof(a)/sizeof(*a),a}
    static const vsop_formula_t models[][3]={
        {TERMS(vsop_lon_Earth),TERMS(vsop_lat_Earth),TERMS(vsop_rad_Earth)},
        {TERMS(vsop_lon_Jupiter),TERMS(vsop_lat_Jupiter),TERMS(vsop_rad_Jupiter)}
    };
#undef TERMS
    double t=days/365250.,v[3]={0};
    for(int i=0;i<3;i++){
        vsop_formula_t f=models[jupiter][i];
        for(int k=f.nseries-1;k>=0;k--) v[i]=v[i]*t+series(f.series[k],t,0);
    }
    double x=v[2]*cos(v[1])*cos(v[0]),y=v[2]*cos(v[1])*sin(v[0]),z=v[2]*sin(v[1]);
    return (struct vec){x+.000000440360*y-.000000190919*z,
        -.000000479966*x+.917482137087*y-.397776982902*z,.397776982902*y+.917482137087*z};
}

static const struct vec pole={-.0144994559663353,-.430299169409101,.902569881273754};
static struct vec satellite(double days,int id) {
    const jupiter_moon_t *m=&JupiterMoonModel[id];
    double t=days+18262.5; // L1.2 epoch, 1950
    double a=series(m->a,t,0)*149597870.7/71492; // Jupiter equatorial radii
    double l=fmod(m->al[0]+t*m->al[1]+series(m->l,t,1),2*M_PI);
    double k=series(m->z,t,0),h=series(m->z,t,1);
    double q=series(m->zeta,t,0),p=series(m->zeta,t,1);
    // Solve Kepler's equation in nonsingular elements.
    double e=l;
    for(int i=0;i<4;i++) e+=(l-e+k*sin(e)-h*cos(e))/(1-k*cos(e)-h*sin(e));
    double b=(h*cos(e)-k*sin(e))/(1+sqrt(1-k*k-h*h));
    double u=a*(cos(e)-k-h*b),v=a*(sin(e)-h+k*b);
    double x=u*(1-2*p*p)+v*2*p*q,y=u*2*p*q+v*(1-2*q*q);
    double z=2*sqrt(1-q*q-p*p)*(q*v-p*u);
    return (struct vec){.999432765338654*x+.0303959428906285*y+pole.x*z,
        -.0336771074697641*x+.902057912352809*y+pole.y*z,.430543388542295*y+pole.z*z};
}

struct moon { struct vec pos,shadow; int casts; };
struct system_view { struct vec sun; struct moon moons[4]; };
static struct vec sky(struct vec a,struct vec x,struct vec y,struct vec z) {
    return (struct vec){dot(a,x),dot(a,y),dot(a,z)};
}

static struct system_view observe(double utc) {
    // Approximate TT-UTC (seconds) and light travel from Jupiter to Earth.
    double days=(utc-946728000+69.184)/86400;
    struct vec earth=planet(days,0),j,eye;
    double emitted=days;
    for(int i=0;i<2;i++){
        j=planet(emitted,1);
        eye=(struct vec){earth.x-j.x,earth.y-j.y,earth.z-j.z};
        emitted=days-sqrt(dot(eye,eye))*499.004784/86400;
    }
    struct vec z=normalized(eye),x=normalized(cross(pole,z)),y=cross(x,z);
    struct system_view view={.sun=sky(normalized((struct vec){-j.x,-j.y,-j.z}),x,y,z)};
    for(int i=0;i<4;i++){
        struct moon *m=&view.moons[i];
        m->pos=sky(satellite(emitted,i),x,y,z);
        // Trace the shadow toward the near surface of the oblate globe.
        struct vec p=m->pos,s=view.sun;
        p.y/=.935; s.y/=.935;
        double b=dot(p,s),a=dot(s,s),d=b*b-a*(dot(p,p)-1);
        if(d<0 || b<0) continue;
        double l=(b-sqrt(d))/a;
        m->shadow=(struct vec){p.x-l*s.x,(p.y-l*s.y)*.935,p.z-l*s.z};
        m->casts=m->shadow.z>0;
    }
    return view;
}
