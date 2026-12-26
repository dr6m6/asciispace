// Stylized projections for configurable space scenes. Coordinates are in
// units of 1/200 frame height. One revolution of the time argument loops.
static double gauss(double x){return exp(-x*x);}
static double softnoise(double x,double y){
    int i=floor(x),j=floor(y);
    double u=x-i,v=y-j;
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    unsigned k=i+7919u*j;
    return (unit(k)*(1-u)+unit(k+1)*u)*(1-v)+(unit(k+7919)*(1-u)+unit(k+7920)*u)*v;
}
static double dust(double x,double y){
    return .48*softnoise(x,y)+.32*softnoise(x*2.9,y*2.9)+.2*softnoise(x*8.1,y*8.1);
}
#include "koi.h"

static double vortex(double x,double y,double time,double arms,double twist,double grain,double density,double *tint){
    double r=hypot(x,y);
    if(r>115) return 0;
    double phi=atan2(y,x)-time;
    double n=dust(r*cos(phi)*.12,r*sin(phi)*.12);
    double band=arms*(phi-twist*log1p(.044*r))+(n-.5)*2.8;
    double arm=exp(2.4*(cos(band)-1));
    double s=fade(1-r/100.);
    *tint=fade(.99-r*.026+.25*n);
    return 1.6*gauss(r/9)+.45*gauss(r/21)+
        s*(.08+(.14+1.5*arm*density)*(.24+pow(n*1.35,2.2)))*(.32+.96*grain+1.6*(grain>.93));
}
static double projection(double x,double y,double t,double *tint){
    double g=.5,r=sqrt(x*x+y*y);
    double u=.94*x-.341*y,v=.341*x+.94*y;
    double k=0;
    *tint=0;
    const double wave=scene.color_wave;
    const double first=scene.controls[0],second=scene.controls[1],third=scene.controls[2];
    switch(scene.shape){
    case WHIRLPOOL:{ // Main spiral with a tidal arm pointing at the companion.
        double X=x+16,Y=(y-5)*(.8+.32*third);
        if(X*X+Y*Y>147*147) break;
        double U=X*cos(t)+Y*sin(t),V=Y*cos(t)-X*sin(t);
        double h=0;
        k=vortex(U,V,0,2,3.54,g,first,tint);
        double d=hypot(U-84,V+36);
        double satellite=vortex((U-84)*3.9,(V+36)*4.6,-t,3,2.2,g,1,&h);
        double bridge=gauss((V+36+18*sin((U-84)*.045))/5.)*gauss((U-63)/22)*.42*g;
        if(second*satellite>k)*tint=fade(h+.4);
        k+=second*(satellite+bridge+.25*gauss(d/17));
        if(wave>0 && k>.025){
            double R=sqrt(X*X+Y*Y);
            double a=cos(.115*R-3*t+.025*V);
            double spark=sq(sq(.5+.5*a));
            *tint+=wave*(fade(.43*(*tint)+.87*spark)-*tint);
            k*=1+wave*(.92*spark-.21);
        }
        break;
    }
    case NURSERY:{ // Protoplanetary disk. Faster inside orbits.
        if(fabs(v)>90 || fabs(u)>157) break;
        double tilt=.15+.25*third;
        double R=hypot(u,v/tilt),phi=atan2(v/tilt,u);
        if(R>135 && r>54) break;
        double n=dust((R*.12),sin(phi*4-t*3+R*.15)+R*.06);
        double bands=.36+.27*cos(.67*R)+.17*cos(1.55*R+2*n)+.19*n;
        k=second*(.38+.56*bands)*(.52+.92*g)*fade((R-13)/18)*fade((135-R)/38);
        *tint=.12+.78*gauss(R/65);
        for(int i=0;i<scene.planet_count;i++){
            double D=(double[]){32,57,84,117}[i],p=t*(double[]){7,3,2,1}[i]+i*2.5;
            k*=1-.96*gauss((R-D)/4.);
            double d=hypot(u-D*cos(p),v-tilt*D*sin(p));
            if(d<9){k+=1.55*gauss(d/2.5)+.39*gauss(d/5);*tint+=fade(1-d/9)*(1-*tint);}
        }
        k+=2*gauss(r/7)+.6*gauss(r/21)+.53*gauss(v/1.1)*gauss(u/37);
        if(wave>0 && R<135 && R>12){
            double spiral=cos(2*phi-4*t+.068*R+.52*n);
            double crest=sq(sq(.5+.5*spiral));
            *tint+=wave*(fade(.42*(*tint)+.93*crest)-*tint);
            k*=1+wave*(.92*crest-.22);
        }
        break;
    }
    case COMET:{ // Dust fan and a narrow, rippling ion tail.
        double X=x+56*cos(.69)+9*cos(t),Y=y-31+6*sin(t);
        double w=.86*X-.51*Y,z=.51*X+.86*Y;
        double d=sqrt(X*X+Y*Y);
        double length=.2+.8*first;
        double L=1.6+.023*w,bend=.0021*w*w,width=.8+.128*w;
        // The dust fan curves away from the ion tail as it lengthens.
        int plasma=w>0 && second>0 && fabs(z+.07*w)<2.5*L+1.6;
        int dust_tail=w>0 && w<215*length && fabs(z-bend)<2.5*width;
        double ion=0,fan=0;
        if(plasma || dust_tail){
            double q=w*.35-5*t;
            double n=dust(w*.07+sin(t),z*.49+cos(t));
            if(plasma) ion=second*(1+.3*cos(q)+.4*n)*gauss((z+.07*w-1.6*sin(.4*q-t))/L)*exp(-w/83);
            if(dust_tail){
                double f=(z-bend)/width;
                fan=(.56+.42*n+.13*cos(q+f*7)+.12*sin(15*f+.03*w))*gauss(f)*exp(-w/(107*length));
                fan*=fade((215*length-w)/51);
            }
        } else if(d>60) break;
        *tint=.35+.55*fan/(fan+ion+.02)-.34*ion/(fan+ion+.02);
        k=ion+fan*(.6+.9*g);
        if(d<=60) k+=1.85*gauss(d/(1+4*third))+.6*gauss(d/(4+10*third))+.18*gauss(d/27);
        *tint=.5+(*tint-.5)*fade((d-5)/10);
        if(wave>0 && ion+fan>.002){
            double a=cos(.125*w-6*t+z*.18+.6*sin(.08*w-2*t));
            double crest=sq(sq(.5+.5*a));
            double weight=wave*fade(w/21);
            *tint+=weight*(fade(.3*(*tint)+.89*crest)-*tint);
            k*=1+weight*(1.55*crest-.29);
        }
        break;
    }
    case BINARY:{ // Accretion stream falling onto the compact star of a binary.
        double separation=.55+.45*first,tilt=.20+.38*second;
        if(r>60*separation+65) break;
        double X=(.966*x+.259*y)/separation,Y=(-.259*x+.966*y)/separation;
        double u=X*cos(t)+Y/tilt*sin(t),v=-X*sin(t)+Y/tilt*cos(t);
        double d=hypot(X+47*cos(t),Y+tilt*47*sin(t))*separation;
        double d2=hypot(X-53*cos(t),Y-tilt*53*sin(t))*separation;
        double h=hypot(u-53,v),b=atan2(v,u-53);
        double n=dust(u*.17+cos(3*t),v*.16+sin(3*t));
        double glow=gauss(d/37);
        double sun=d<27 ? .34+.47*sqrt(1-sq(d/27))+.68*(n-.45) : .24*exp(-(d-27)/7);
        sun+=.19*glow+.17*gauss((d-27)/1.8);
        double disc=gauss((h-17)/10)*(.61+.23*sin(h*.66+b*3-7*t))*(.4+g);
        double flow=third*gauss((v-12*sin((u+23)*.059))/4)*fade((u+32)/18)*fade((40-u)/8)*(.44+.25*sin(.32*u-9*t)+.3*g);
        *tint=fade(sun*2+flow);
        k=sun+disc+flow+1.9*gauss(d2/6)+.28*gauss(d2/12);
        if(wave>0 && k>.02){
            double pulse=.5+.5*cos(.107*(u-35)-5*t);
            double stream=sq(sq(pulse))*fade(flow*5);
            double rim=sq(sq(.5+.5*cos(2*b-5*t+.14*h)))*fade(disc*3);
            double flash=sq(sq(.5+.5*cos(5*t-.45)))*gauss(d2/19);
            *tint+=wave*(fade(*tint+.96*rim+flash-.95*stream)-*tint);
            k*=1+wave*(1.72*stream+.9*rim+flash);
        }
        break;
    }
    case HELIX:{ // Planetary nebula, two inclined shells and radial knots.
        if(r>120) break;
        double U=(.83*x+.557*y),V=(.83*y-.557*x)/.79;
        double R=hypot(U,V),p=atan2(V,U);
        double n=dust(U*.072+.74*cos(t),V*.072+.74*sin(t));
        double m=dust(U*.27+.83*sin(t),V*.27+.83*cos(t));
        double shell=R+11*third*(n-.5)+3*cos(5*p+.8*sin(t));
        double q=5*p+sin(3*p)+t;
        double rays=pow(.5+.5*cos(68*p+2*n),6);
        double inner=.36*second*gauss(R/45)+.59*gauss((shell-39)/13);
        double outer=(.8+.24*cos(q))*gauss((shell-61)/(3+7*first))+.21*gauss((shell-71)/15);
        k=(inner+outer)*(.4+.9*n)*(.27+.5*m+.6*g+.4*third*rays);
        k+=second*(1.6*gauss(r/1.7)+.32*gauss(r/5));
        *tint=fade((shell-40)/22);
        if(wave>0){
            // Two outward color waves per loop, with a faster luminous crest.
            double a=atan2(y,x);
            double ray=cos(.175*r-3*t+1.6*sin(3*a-2*t)+.75*sin(5*a+t));
            double crest=.5+.5*cos(.106*r-2*t+2*sin(2*a-t)+.25*ray);
            double target=fade(.38*(*tint)+.79*crest*crest-.05);
            *tint+=wave*(target-*tint);
            k*=1+wave*(-.15+.22*ray+.60*pow(.5+.5*ray,7));
        }
        break;
    }
    case SOMBRERO:{ // Disk seen edge on, with a bright bulge behind a dust lane.
        double U=.98*x-.199*y,V=.98*y+.199*x;
        double tilt=.04+.13*first;
        if(fabs(V)>98 || fabs(U)>190) break;
        double R=hypot(U,V/tilt);
        if(R>142 && hypot(U,V*1.5)>132 && fabs(V)>4) break;
        double p=atan2(V/tilt,U);
        double n=dust(R*.09,cos(4*p-3*t+R*.10)+.3*sin(p-t));
        double arms=pow(.5+.5*cos(2*p-2*t+R*.20+3*n),2);
        double disk=(.26+.54*arms)*fade((142-R)/49)*(.42+.96*g)*(.4+n);
        double core=1.11*gauss(hypot(U,V*1.36)/26)+.31*gauss(hypot(U,V*1.5)/61);
        double lane=V-53*tilt*sqrt(fmax(0,1-sq(U/127)))+2*n;
        k=(core*third+disk)*(1-.96*fade(second*2)*gauss(lane/(.3+4.2*second)))+.15*gauss(V/2)*gauss(U/110);
        *tint=fade(1.0-fabs(V)*.026+.4*g);
        if(wave>0 && k>.015){
            double band=.5+.5*cos(.075*U-3*t+.053*V+1.4*gauss(V/15));
            double crest=sq(sq(band));
            *tint+=wave*(fade(.27*(*tint)+.9*band*band)-*tint);
            k*=1+wave*(.9*crest-.21);
        }
        break;
    }
    case PULSAR:{ // Rotating magnetic axis with opposing beams and field loops.
        double theta=.36+.46*first*cos(2*t);
        double U=cos(theta)*x-sin(theta)*y,V=sin(theta)*x+cos(theta)*y;
        double D=fabs(V);
        double width=1.4+.12*second*D;
        if(r>74 && fabs(U)>3*width) break;
        double cone=gauss(U/width)*gauss(D/66);
        k=cone*(.7+.3*sin(6*t-.24*D)+.4*g)*(.82+.6*sq(sin(2*t)));
        if(r<82 && third>0) for(int i=1;i<=5;i++){
            double A=12+i*10;
            double d=r-A*sq(U/(r+.01));
            k+=third*gauss(d/1.6)*(.35+.25*sin(2*t-r*.19+i*2))*gauss(r/64);
        }
        k+=1.45*gauss(r/9)+.27*gauss(r/16)+.27*gauss(U/1.3)*gauss(V/88);
        *tint=fade(r/36)*fade(fabs(U)/13);
        if(wave>0 && k>.01){
            double pulse=sq(sq(.5+.5*cos(.124*r-6*t)));
            double arc=fade(fabs(U)/width);
            *tint+=wave*((arc+(1-2*arc)*pulse)-*tint);
            k*=1+wave*(1.65*pulse-.32);
        }
        break;
    }
    case SUN:{ // Solar limb with closed prominence loops and active regions.
        if(r>114) break;
        double R=44,limb=r-R;
        double a=atan2(y,x);
        double n=dust(x*.13+2*cos(t),y*.13+2*sin(t));
        if(limb<0){
            double m=dust(x*.47+sin(t),y*.47+cos(t));
            double z=sqrt(1-sq(r/R));
            double lon=atan2(x,z*R)-t;
            k=(.47+.60*n+.32*m+.11*g)*(.56+.44*z);
            k*=1-.84*fade(.84*third)*gauss((y-10)/(2+2*third))*pow(.5+.5*cos(lon*4),18);
        } else {
            k=second*(.18+.35*n)*exp(-limb/12);
            k+=.6*gauss(limb/2)+.18*second*pow(.5+.5*cos(a*90+6*n),5)*exp(-limb/22);
            if(limb<40 && first>0) for(int i=0;i<5;i++){
                double p=a-i*1.256+.7+.056*sin(t+i);
                double l=6+(i%3)*5+3*cos(t*2+i);
                double U=sin(p)*r,V=cos(p)*r-R;
                double d=hypot(U,V*.85)-l;
                k+=first*gauss(d/1.6)*(.32+.45*n+.2*sin(t*4+U*.3))*fade((V+5)/6);
            }
        }
        *tint=fade(.6-limb*.12-.44*n);
        if(wave>0 && k>.01){
            double zone=.5+.5*cos(3*a-2*t+.14*limb+3*n);
            double flare=sq(sq(zone))*fade((limb+39)/33);
            *tint+=wave*(fade(.16+.96*flare+.42*zone*fade(r/26)+.2*n)-*tint);
            k*=1+wave*(flare*(.52+1.6*fade(limb/8))-.14);
        }
        break;
    }
    }
    return k*fade((k-.009)/.08);
}

// Half extents in scene units. Include faint light beyond the nominal
// 320 x 200 composition, even when it rotates past the top or bottom.
enum { MAX_EXTENT=512 };
struct extent { int left,right,height; };
static struct extent space_extent(void){
    switch(scene.shape){
    case WHIRLPOOL: return (struct extent){166,140,190};
    case COMET: return (struct extent){120,MAX_EXTENT,330};
    case NURSERY: return (struct extent){138,138,104};
    case KOI: return (struct extent){144,144,122};
    case HELIX: return (struct extent){122,122,122};
    case SUN: return (struct extent){116,116,116};
    case SOMBRERO: return (struct extent){194,194,126};
    case PULSAR: return (struct extent){180,180,180};
    default: return (struct extent){156,156,156};
    }
}

// Interpolate at each glyph from the two surrounding projection rows.
// Reuse overlapping rows, skipping invisible rows at small scales.
enum { HALF_WIDTH=MAX_EXTENT/2 }; // One sample every two scene units.
struct radiance { float light,tint; };
struct projection_rows {
    struct radiance line[2][2*HALF_WIDTH+1];
    int last;
    double time,fy;
    const struct radiance *a,*b;
};
static void project_rows(struct projection_rows *rows,double y,double left,double right){
    int j=floor(y*.5);
    int start=(int)(HALF_WIDTH-left*.5),end=(int)(HALF_WIDTH+right*.5)+1;
    unsigned index=(unsigned)j%2;
    rows->a=rows->line[index];
    rows->b=rows->line[1-index];
    rows->fy=y*.5-j;
    for(int row=j;row<=j+1;row++){
        if(row<=rows->last) continue;
        struct radiance *line=rows->line[(unsigned)row%2];
        for(int x=start;x<=end;x++){
            double tint;
            double value=projection((x-HALF_WIDTH)*2,row*2,rows->time,&tint);
            line[x]=(struct radiance){value,tint};
        }
        rows->last=row;
    }
}
static double space_sample(const struct projection_rows *rows,double x,unsigned seed,double *tint) {
    double u=x*.5+HALF_WIDTH;
    int i=(int)u;
    const struct radiance *a=rows->a+i,*b=rows->b+i;
    double fx=u-i,fy=rows->fy;
    double light=(a[0].light*(1-fx)+a[1].light*fx)*(1-fy)+(b[0].light*(1-fx)+b[1].light*fx)*fy;
    if(light<.001) return 0;
    *tint=(a[0].tint*(1-fx)+a[1].tint*fx)*(1-fy)+(b[0].tint*(1-fx)+b[1].tint*fx)*fy;
    double g=unit(seed);
    if(scene.shape==WHIRLPOOL) return light*(.36+1.3*g+1.9*(g>.93));
    if(scene.shape==HELIX || scene.shape==SOMBRERO) return light*(.52+.96*g);
    return light*(.75+.5*g);
}
