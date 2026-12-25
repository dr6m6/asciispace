// Spin and flutter at different rates. Each sprite fits within a 21px
// square, including the longest stem at maximum scale.
enum { PETALS=2, SEEDS, LEAVES };
static void drifting_sprite(uint32_t *dst,int w,int h,struct patches *patches,int i,double time){
    unsigned k=i*16+71;
    double phase=unit(k)*2*M_PI,z=.54+.58*unit(k+1);
    double v=fmod(time/12*(1+(unit(k+2)>.78))+unit(k+3),1.);
    double a=time*(2*M_PI/12);
    int x=unit(k+4)*(w+80)-40+56*sin(a+phase)+21*sin(3*a+phase)+64*v;
    int y=v*(h+46)-23;
    if(x<10 || y<10 || x+11>w || y+11>h) return;
    double angle=.7*sin(a*3+phase)+.35*sin(a*5+phase);
    if(scene.season==LEAVES) angle+=phase+2*a;
    if(scene.season==PETALS) angle+=phase+a;
    double sn=sin(angle),cs=cos(angle);
    double flip=scene.season==SEEDS ? 1 : .72+.28*cos(a*5+phase);
    int alpha=102+153*unit(k+1);
    save_patch(patches,dst,w,(y-10)*w+x-10,21,21);
    for(int j=-10;j<=10;j++)for(int l=-10;l<=10;l++){
        double u=(cs*l+sn*j)/(z*flip),v=(cs*j-sn*l)/z;
        double f=0;
        if(scene.season==PETALS){
            double d=sq(u/4)+sq((v+1)/6);
            if(d<1 && v>-7+fmax(0,2-fabs(u)*1.64)) f=.6+.38*fade(-v/6+.55)+.14*(u<0);
        } else if(scene.season==SEEDS){
            if(fabs(u)<.55 && v>-.2 && v<6) f=.8;
            if(sq(u/1.26)+sq((v-6)/1.8)<1) f=1;
            double d=u*u+v*v;
            if(v<0 && d<49 && fabs(atan2(u,-v))<1.53){
                if(fabs(sin(8*atan2(u,-v)))<.49) f=.9;
                if(d>5.6*5.6) f=.64;
            }
        } else if(u*u+v*v<=81){
            double b=atan2(u,-v);
            double edge=5.5+1.67*cos(b*7)+.7*cos(b*14)+.82*cos(b);
            if(u*u+v*v<edge*edge && v<4.2) f=.68+.28*(u>0)+.16*cos(b*7);
            if(fabs(u)<.6 && v>-5 && v<8) f=.55;
        }
        if(f>0) dst[(y+j)*w+x+l]=blend(scene.background,scene.snow_color,byte(alpha*f));
    }
}
