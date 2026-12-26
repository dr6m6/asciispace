// Polar coordinates keep each fish curved along its path. The head leads,
// with a progressively larger, delayed lateral stroke towards the tail.
static double koi_water(double x,double y,double r,double angle,double t){
    if(!scene.controls[2]) return 0;
    static const int centers[][2]={{-80,-26},{78,32},{-16,55}};
    double rings=0;
    for(int i=0;i<3;i++){
        double dx=x-centers[i][0],dy=y-centers[i][1];
        if(dx*dx+dy*dy>56*56) continue;
        double phase=t/M_PI+i*.36;
        phase-=floor(phase);
        double d=sqrt(dx*dx+dy*dy)-phase*50;
        if(d>5 || d< -11) continue;
        rings+=.43*pow(sin(phase*M_PI),.64)*(gauss(d/1.2)+.55*gauss((d+7)/.8));
    }
    double swell=.5+.5*cos(.7*r+1.3*sin(4*angle-2*t)+2*t);
    return scene.controls[2]*(rings*(.7+.3*cos(4*angle+t))+.12*gauss((r-59)/37)*sq(sq(swell))*swell);
}

static double koi_sample(double x,double y,double t,double *tint){
    double r=sqrt(x*x+y*y),angle=atan2(y,x);
    *tint=0;
    if(r>100) return koi_water(x,y,r,angle,t);
    for(int i=0;i<2;i++){
        double head=t+M_PI*i-.38+.08*sin(t*2+i);
        double u=(head-angle)*48;
        u-=floor((u+24)/(96*M_PI))*96*M_PI;
        if(u< -15 || u>112) continue;
        double stroke=sin(t*6-u*.084+i*3)*scene.controls[0];
        double v=r-48-(2+.09*fmax(0,u))*stroke-3*cos(2*t+i);
        double side=fabs(v),hue=i?.03:.96;
        double width=u<0 ? 15*sqrt(fmax(0,1-sq(u/15))) : 15-11*fade((u-7)/56)+1.4*sin(u*.091);
        if(u<68 && side<width){
            double n=dust(u*.15,v*.18);
            double patch=sin(.25*u+.2*v+6*n)+.7*sin(.45*v-3*n);
            double light=.62+.33*n-.35*sq(v/width)+.39*gauss((width-side)/1.1);
            *tint=patch>2.04-1.52*scene.controls[1] ? 1-hue : hue;
            if(patch< -2.05+scene.controls[1]) light*=.26;
            if(u>8) light+=.16*pow(.5+.5*cos(u*1.5+cos(1.7*v)),3);
            if(u>10 && u<52 && side<1.6+.6*sin(.4*u)){light=1.04;*tint=hue;}
            if(fabs(u-6+4*sq(v/15))<.7 && side>6) light*=.31;
            if(sq(u+6)+sq(side-10)<sq(3.2)){
                *tint=0;
                return sq(u+7)+sq(side-10)<sq(1.1) ? 1 : .045;
            }
            return light;
        }
        // Paired fins, then the two trailing lobes of the tail.
        for(int fin=1;fin>=0;fin--){
            double p=(side-(fin?4:10))/(fin?16:23);
            if(p<=0 || p>=1) continue;
            double f=(u-(fin?43:6))/(fin?24:33);
            double l=f-.53*p-.14*p*p*sin(5*t+i+fin);
            if(l>0 && l<(.66+.26*p)*sqrt(1-p*p)){
                *tint=hue;
                return .29+.42*sq(sq(.5+.5*cos(29*l/(.4+p))))+.21*p;
            }
        }
        if(u>58){
            double z=(u-58)/54,b=(v+stroke*z*8)/(4+z*24);
            if(fabs(b)<1 && z<1-.5*gauss(b*3)-.26*sq(sq(sq(b)))){
                *tint=hue;
                return .23+.58*sq(sq(.5+.5*cos(31*b+2*sin(5*z))))+.32*fabs(b);
            }
        }
    }
    return koi_water(x,y,r,angle,t);
}
