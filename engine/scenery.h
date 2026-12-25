// Coordinates are in character widths. Each function returns light at a
// point before the shared glyph, glow and palette passes.
static double sq(double x) {return x*x;}
static double fade(double x) {return x<0 ? 0 : x>1 ? 1 : x;}
static double line_at(double distance,double width) {
    return fade(width+.7-fabs(distance));
}

static double luna(double x,double y,double t) {
    double u=(.96*x+.28*y)/61, v=(.96*y-.28*x)/61;
    double d=u*u+v*v;
    if(d>1) return 0;
    double z=sqrt(1-d);
    double lon=atan2(u,z)*256/M_PI+512*(2+fmod(t/24,1));
    int i=(int)lon,j=(int)(80+80*v+.5);
    double a=lunar[j][i%512],b=lunar[j][(i+1)%512];
    double light=fade(.58*z-.77*u-.23*v);
    return (a+(b-a)*(lon-i))/255*(.12+sqrt(light))+.44*fade(1-26*(1-d));
}

static double saturn(double x,double y,double t) {
    double u=.94*x-.342*y,v=.342*x+.94*y;
    double d=sq(u/41)+sq(v/38), ring=sqrt(u*u+sq(v/.24));
    double a=t*M_PI/6;
    double moon=sq(u-99*cos(a))+sq(v-29*sin(a));
    if(moon<30 && (sin(a)>0 || d>1)) return .95-.014*moon;
    if(ring>52 && ring<89 && (v>0 || d>1)){
        double bands=.52+.19*cos(.61*ring)+.11*sin(1.7*ring);
        if(ring>71 && ring<76) bands*=.1;
        if(ring>84) bands*=.35;
        return bands+.46*line_at(ring-80,1);
    }
    if(d>=1) return 0;
    double z=sqrt(1-d), lat=v+10*z;
    double cloud=lat+.9*sin(u*.14+a*2+lat*.25);
    double bands=.78+.12*sin(cloud*.49)+.08*cos(1.23*cloud)+.12*sin(.22*cloud);
    return bands*(.17+.86*fade(.76*z-.016*u-.012*v))+.35*fade(1-20*(1-d));
}

static double jelly(double x,double y,double t) {
    double a=t*M_PI/2, pulse=sin(a);
    y+=5*cos(a);
    x+=.16*y+5*sin(.033*y-a);
    if(fabs(x)>52) return 0;
    double w=44+5*pulse,u=x/w,v=(y+17)/(42-4*pulse);
    double rim=3*cos(u*16)+6*u*u;
    if(y<-17+rim){
        double d=sqrt(sq(u)+sq(v));
        if(d>1.02) return 0;
        double rib=cos(17*atan2(u,.32-v));
        return .21+.2*d+.18*rib+.46*line_at((d-1)*w,1.3)
            +.45*line_at(y+17-rim,2)+.18*line_at((d-.77)*w,1);
    }
    double h=(y+17)/96, light=0;
    for(int i=-5;i<=5;i++){
        double end=.89+.11*cos(i*4)-.012*i*i;
        if(h>end) continue;
        double filament=i*w*.18*(1-.38*h)+h*10*sin(10*h-a+i)+3*sin(16*h-2*a+i);
        double width=(i>=-1 && i<=1) ? 3+1.6*sin(h*28+i*3-a) : 1.1;
        double value=line_at(x-filament,width*(1-h/end));
        light=fmax(light,value*(.67+.26*cos(17*h+i-a))*fade((end-h)*7));
    }
    return light;
}

static double bloom(double x,double y,double t) {
    double r=sqrt(x*x+y*y),a=t*M_PI/4;
    if(r>77) return 0;
    if(r<9) return .68+.32*cos(1.5*r);
    double angle=atan2(y,x);
    double light=0;
    for(int i=0;i<3;i++){
        double open=.5+.5*cos(a-1.6*i);
        double length=60-16*i+14*open;
        double h=(r-7)/length;
        if(h>=1) continue;
        double theta=angle+.52*i+.18*sin(a+i)+.28*h;
        double edge=(.5+.5*cos((8+i*2)*theta))*sin(M_PI*h);
        if(edge<.18) continue;
        light=.16+.55*edge+.7*fade(1-8*(edge-.18))+.16*cos(46*edge);
    }
    return light;
}

static double helix(double x,double y,double t) {
    double u=.8*x-.6*y, v=.6*x+.8*y;
    if(fabs(u)>87) return 0;
    double a=u*.082+t*M_PI/3;
    double w=25*cos(a),z=sin(a);
    double strand=fmax(line_at(v-w,3.8)*(.7+.3*z),line_at(v+w,3.8)*(.7-.3*z));
    double rung=line_at(remainder(u,6),.95)*fade(fabs(w)-fabs(v));
    return fmax(strand,rung*.53)*fade((87-fabs(u))*.12);
}

static double tide(double x,double y,double t) {
    double a=t*M_PI/4;
    if(y<1){
        double ridge=-.23*fabs(x)+7*sin(x*.081)+3*cos(x*.183)+1.4*sin(x*.47);
        if(y>ridge) return fade((108-fabs(x))/55)*(.18+.64*line_at(y-ridge,1)+.14*line_at(y-ridge-5,1));
        double d=sqrt(x*x+sq(y+20));
        if(d>38) return 0;
        return (.72-.004*y)*fade((38-d)*.75)*fade(-y*.069+.92*sin(y*.88));
    }
    double ripple=sin(.86*y+2*a+.7*sin(.15*x+a)+.5*sin(.37*x-.3*y-a));
    double trail=fade(1-fabs(x+6*sin(.4*y+a))/(40-.23*y));
    return fade(1-y/70)*fade(1-fabs(x)/105)*fade(1.6*ripple)*(.36+1.3*trail);
}

// Separable box filter. Keep the two halo radii in the same channels as
// the precomputed grids so glow controls behave identically for both.
static void halo_pass(unsigned char *cells,int source,int dest,int rx,int ry) {
    static int sums[ROWS*COLS];
    for(int y=0;y<ROWS;y++){
        int sum=0;
        for(int x=-rx;x<COLS;x++){
            int k=y*COLS+x;
            if(x+rx<COLS) sum+=cells[4*(k+rx)+source];
            if(x>rx) sum-=cells[4*(k-rx-1)+source];
            if(x>=0) sums[k]=sum;
        }
    }
    for(int x=0;x<COLS;x++){
        int sum=0;
        for(int y=-ry;y<ROWS;y++){
            int k=y*COLS+x;
            if(y+ry<ROWS) sum+=sums[k+ry*COLS];
            if(y>ry) sum-=sums[k-(ry+1)*COLS];
            if(y>=0) cells[4*k+dest]=sum/((2*rx+1)*(2*ry+1));
        }
    }
}

#include "collection.h"

static const unsigned char *scenery(double t) {
    static unsigned char cells[ROWS*COLS*4];
    static double (*const sample[])(double,double,double)={
        [LUNA]=luna,[SATURN]=saturn,[JELLY]=jelly,[BLOOM]=bloom,[HELIX]=helix,[TIDE]=tide,
        [ABYSS]=abyss,[ECLIPSE]=eclipse,[GALAXY]=galaxy,[CRYSTAL]=crystal,[SAND]=sand,
        [ROSE]=rose,[AURORA]=aurora,[MANTA]=manta,[EYE]=eye,[PEAKS]=peaks
    };
    if(scene.shape==TORUS || scene.shape==SAKURA){
        memset(strokes,0,sizeof strokes);
        if(scene.shape==TORUS) torus(t);
        else sakura(t);
    }
    static const char ramp[]=".,':-+;!x*/oVXYZAHNMW8%#@&$";
    for(int j=0;j<ROWS;j++) for(int i=0;i<COLS;i++){
        int k=j*COLS+i;
        double x=i+.5-COLS*.5,y=(j+.5-ROWS*.5)*1.5;
        double v=sample[scene.shape] ?
            (fabs(x)>111 || fabs(y)>84 ? 0 : sample[scene.shape](x,y,t)) : strokes[k];
        double value=fade(v*(.86+.28*unit(k)));
        cells[4*k]=value<.045 ? ' ' : ramp[(int)(value*(sizeof ramp-2))];
        cells[4*k+1]=value*255;
    }
    if(scene.glow_level){
        halo_pass(cells,1,2,2,1);
        halo_pass(cells,2,3,7,5);
        halo_pass(cells,3,3,7,5);
    }
    return cells;
}
