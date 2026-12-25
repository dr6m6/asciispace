// Some scenes are easier to draw as projected curves than distance fields.
// Accumulate coverage at character resolution, then use the same ink pass.
static float strokes[ROWS*COLS];
static void dab(double x,double y,double radius,double light) {
    double u=x+(COLS-1)*.5,v=y/1.5+(ROWS-1)*.5;
    for(int j=(int)(v-radius);j<=v+radius+1;j++){
        if((unsigned)j>=ROWS) continue;
        for(int i=(int)(u-radius-1);i<=u+radius+1;i++){
            if((unsigned)i>=COLS) continue;
            double d=sqrt(sq(i-u)+sq(1.5*(j-v)));
            float value=light*fade(radius+.65-d);
            if(value>strokes[j*COLS+i]) strokes[j*COLS+i]=value;
        }
    }
}

static void torus(double t) {
    double a=t*M_PI/6,tilt=.87+.43*sin(a);
    double c=cos(tilt),s=sin(tilt),roll=.47*cos(a);
    for(int family=0;family<2;family++){
        int rings=family?12:28,steps=family?480:176;
        for(int j=0;j<rings;j++) for(int i=0;i<steps;i++){
            double u=2*M_PI*(family?(double)i/steps:(double)j/rings)+a;
            double v=2*M_PI*(family?(double)j/rings:(double)i/steps)+a;
            double r=50+22*cos(v),x=r*cos(u),y=r*sin(u)*c-22*sin(v)*s;
            double z=r*sin(u)*s+22*sin(v)*c;
            dab(x*cos(roll)-y*sin(roll),x*sin(roll)+y*cos(roll),.91,.56+.006*z);
        }
    }
}

static void branch(double x,double y,double a,double len,int depth,unsigned seed,double wind) {
    double bend=.42*(unit(seed)-.5)+wind*.026;
    for(int i=0;i<36;i++){
        double u=i/35.;
        x+=len*sin(a+bend*u)/36;
        y-=len*cos(a+bend*u)/36;
        dab(x,y,.58+.12*depth*depth*(1-.38*u),.58+.18*sin(u*6));
    }
    if(!depth){
        for(int i=0;i<21;i++){
            unsigned k=seed*71+i*4;
            double p=unit(k)*2*M_PI,r=10*sqrt(unit(k+1));
            dab(x+r*cos(p),y+.72*r*sin(p),.7+1.9*unit(k+2),.25+.75*unit(k+3));
        }
        return;
    }
    branch(x,y,.76*a-.27-.72*unit(seed+11),len*.79,depth-1,seed*3+1,wind);
    branch(x,y,.76*a+.27+.72*unit(seed+19),len*.82,depth-1,seed*3+2,wind);
    if(depth==3) branch(x,y,a*.3,len*.95,depth-1,seed*3,wind);
}

static void sakura(double t) {
    double a=t*M_PI/5;
    branch(-8,53,.13,32,5,39,sin(a));
    for(int i=0;i<65;i++){
        double u=fmod(t/10+unit(i+50),1);
        double x=124*unit(i+100)-60+29*u+6*sin(3*a+i);
        dab(x,-34+100*u,1.1+.49*cos(5*a+i),fade(6*u)*fade(7-7*u));
    }
    for(int i=-42;i<=42;i++) dab(i-8,53+.002*i*i,4*fade(1-fabs((double)i)/42),.55);
}

static double abyss(double x,double y,double t) {
    double u=.981*x-.194*y,v=.194*x+.981*y;
    double r=sqrt(u*u+v*v);
    if(r>103) return 0;
    double a=t*M_PI/5;
    // The far side of the disk bends over the shadow, the near side
    // passes in front of it. Keep the inner photon ring stationary.
    double bend=39*exp(-sq(u/33));
    double far=sqrt(u*u+sq((v+bend)/.21));
    double near=sqrt(u*u+sq((v-4)/.15));
    double ring=.72*line_at(r-29,1.35);
    double d=v>3 ? near : far;
    if(v>3 && d<29) d=29;
    if(v<3 && (r<29 || v>-bend)) return ring;
    double phase=atan2(v,u)-a;
    double gas=.58+.26*sin(.53*d+phase*4)+.14*cos(1.7*d-6*phase)
        +.56*pow(.5+.5*cos(.085*d+phase*3),6);
    return fmax(ring,gas*fade((100-d)/45)*(.89-.006*u)+.37*line_at(v-3,1.15)*fade((98-r)/40));
}

static double eclipse(double x,double y,double t) {
    double a=t*M_PI/6,r=sqrt(x*x+y*y),p=atan2(y,x);
    double edge=45+3.8*sin(a)*cos(p-.7);
    if(r<edge) return 0;
    double flame=sin(p*31+a)+.55*cos(p*59-a*2)+.32*sin(p*81-3*a);
    double glow=exp(-(r-edge)/(6+2.3*flame));
    double flash=exp(-sq((x+32)/5)-sq((y+32)/5))*(1+sin(a));
    return glow*(.67+.29*sin(a)*cos(p+2.44))+.6*line_at(r-edge,1.2)+flash;
}

static double galaxy(double x,double y,double t) {
    double u=.93*x-.368*y,v=(.368*x+.93*y)*1.63;
    double r=sqrt(u*u+v*v);
    if(r>100) return 0;
    double arm=atan2(v,u)*3-10*log(1+r/17)+t*M_PI/8;
    double grain=unit((int)(x+180)+COLS*(int)(y+100));
    double dust=pow(.5+.5*cos(arm+.66*sin(.41*r+arm)),3);
    return fade((98-r)/43)*(.98*exp(-sq(r/17))+.11+.72*dust)*(.23+grain*1.04)
        +(grain>.982 ? .63 : 0)*fade((105-r)/21);
}

static double crystal(double x,double y,double t) {
    double a=t*M_PI/5;
    y+=5*sin(a);
    double h=fabs(y);
    if(h>66 || fabs(x)>38) return 0;
    double light=0;
    for(int i=0;i<6;i++){
        double p=a+i*M_PI/3,q=p+M_PI/3;
        double l=36*sin(p),r=36*sin(q);
        double yl=24+7*cos(p),yr=24+7*cos(q);
        if(r<=l) continue;
        double u=fade((x-l)/(r-l)), seam=yl+u*(yr-yl);
        double k=h>seam ? (66-h)/(66-seam) : 1;
        double edge=fmin(x-k*l,k*r-x);
        if(edge<-.6) continue;
        double face=.36+.23*cos(2*p+.7)+(h>seam?.18:0);
        double shine=.34*line_at(y+1.4*x-64*sin(a),2.3);
        light=fmax(light,face+.52*line_at(edge,1)+.52*line_at(h-seam,1)+shine);
    }
    return light;
}

static double sand(double x,double y,double t) {
    double phase=fmod(t/10+.25,1), turn=fade((phase-.86)/.14);
    double a=M_PI*turn*turn*(3-2*turn);
    double u=x*cos(a)+y*sin(a),v=y*cos(a)-x*sin(a);
    double w=fabs(u),h=fabs(v);
    if(w>44 || h>67) return 0;
    if(h>56) return line_at(h-61,3.8)*(.74+.24*cos(h*1.4));
    double glass=3+31*sq(sin(h*M_PI/105));
    double frame=.55*line_at(w-39,1.4)+.87*line_at(w-glass,1.45);
    if(w>glass-2) return frame;
    double f=fade(phase/.86);
    double height=54*pow(v<0 ? f : 1-f,.44);
    double fill=fade(h-height+.8)*(.71+.2*cos(.53*h));
    double stream=v>0 ? line_at(w,1.3)*(.64+.36*sin(v*1.13-24*t))*fade((1-f)*12) : 0;
    return fmax(frame,fmax(fill,stream));
}

static double rose(double x,double y,double t) {
    double a=t*M_PI/4,open=.5+.5*cos(a);
    x+=5*sin(y*.04);
    double stem=y>0 && y<70 ? .64*line_at(x,1.8) : 0;
    for(int side=-1;side<=1;side+=2){
        double u=side*x/37;
        if(u<0 || u>1) continue;
        double v=y-46-9*side+u*23;
        double edge=11*sin(M_PI*u);
        if(fabs(v)<edge) stem=.31+.44*line_at(v,.9)+.25*cos(21*u+fabs(v)*.46);
    }
    double v=(y+27)/.93,r=sqrt(x*x+v*v);
    if(r>49) return stem;
    double angle=atan2(v,x),light=stem;
    for(int i=4;i>=0;i--){
        double scale=7+i*(7.1+2*open);
        double p=angle+2.4*i+.27*sin(a-.62*i)+.055*r;
        double bound=scale*(.86+.13*cos((i<2?2:3)*p)+.05*sin(5*p));
        if(r>bound) continue;
        double fold=bound-r;
        light=.16+.72*exp(-fold*.19)+.13*cos(p*3)+.09*sin(1.2*fold);
    }
    return light;
}

static double aurora(double x,double y,double t) {
    double a=t*M_PI/6,light=0;
    for(int i=0;i<3;i++){
        double u=.058*x+i*2.7;
        double wave=1.6*sin(.62*u+a+i)+.33*cos(1.3*u-a);
        double h=19+13*sin(u+wave)+10*cos(.41*u+a)-9*i-y;
        if(h<0) continue;
        double rays=.67+.16*sin(8*u-2*a+wave)+.11*sin(28*u+wave)+.13*cos(64*u-a);
        light+=rays*fade(h/5)*exp(-h/23)*(.68+.32*cos(u-a));
    }
    return light*fade((107-fabs(x))/32)*fade((y+78)/21);
}

static double manta(double x,double y,double t) {
    double a=t*M_PI/3;
    double u=.95*x+.312*y,v=.95*y-.312*x+9;
    double w=fabs(u),h=w/89;
    double tail=0;
    if(v>17 && v<88){
        double k=(v-17)/71;
        tail=line_at(u-12*k*sin(a-4*k),2.3-2*k)*(.87-.4*k);
    }
    if(h>=1) return tail;
    // A wave travels from the shoulders to the two wing tips.
    double bend=h*h*27*sin(a-2*h);
    double lead=-27+13*h-13*h*h+bend;
    double back=lead+52*sq(1-h)+12*h*(1-h);
    double horns=.85*line_at(w-14-3*cos(v*.25),3.7)*fade((v+45)/5)*fade((-v-22)/6);
    if(v<lead || v>back) return fmax(tail,horns);
    double rib=(v-lead)/(back-lead+.01);
    double spots=sin(w*.58+v*.45)*cos(.64*v-w*.22);
    return .29+.18*cos(h*10)+.47*exp(-rib*5)+.28*line_at(v-back,1.4)
        +.28*fade((spots-.36)*5)+.42*exp(-sq(w/7));
}

static double eye(double x,double y,double t) {
    double a=t*M_PI/4;
    if(fabs(x)>82) return 0;
    double lid=36*cos(x*M_PI/164)*(1-.99*pow(.5-.5*cos(a),42));
    double edge=fabs(y)-lid;
    if(edge>0) return .85*line_at(edge,2.4)+.48*line_at(edge-8,1)*fade((64-fabs(x))/10);
    x+=10*sin(a);
    double r=sqrt(x*x+y*y),p=atan2(y,x);
    double pupil=13+3*sin(a*2);
    if(sq(x+11)+sq(y+11)<27 || sq(x+5)+sq(y+18)<5) return 1;
    if(r<pupil) return 0;
    if(r>33) return .12+.65*line_at(edge,2.2);
    return .54+.19*cos(52*p+.3*r)+.14*sin(23*p-.5*r)+.32*line_at(r-pupil,2)+.18*line_at(r-32,1);
}

static double peaks(double x,double y,double t) {
    double a=t*M_PI/6;
    double ridge=fmin(-54+.84*fabs(x+11),-32+.93*fabs(x-41));
    ridge=fmin(ridge,-22+.78*fabs(x+61))+2.6*sin(.31*x)+1.4*cos(.76*x);
    double light=0;
    if(y>=ridge){
        double rock=cos(.49*x-.4*y+1.6*sin(.3*y))+.45*sin(1.7*x-.9*y);
        light=.21+.15*rock+.52*fade((ridge+11+5*rock-y)/9)+.28*line_at(y-ridge,1);
    }
    for(int i=0;i<3;i++){
        double fog=y-11*i-6*sin(x*.049+a+i*4)-4*cos(x*.11-a);
        light+=.42*exp(-sq(fog/6))*(.62+.38*sin(.061*x-2*a+i));
    }
    return light*fade((101-fabs(x))/23)*fade((52-y)/32);
}
