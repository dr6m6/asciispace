// Look up the resting pose for each destination cell. Coordinates are in
// character widths about the centre, so a rotation keeps its aspect ratio.
struct pose {
    double time, cosine, sine, stroke, sweep;
};

static struct pose pose_at(double t) {
    double angle=scene.shape==2 ? .32*t : .19*sin(.86*t);
    return (struct pose){
        .time=t,.cosine=cos(angle),.sine=sin(angle),
        .stroke=.5-.5*cos(3.8*t),.sweep=sin(3.8*t)
    };
}

static int sample_cell(const struct pose *p,const unsigned char *grid,
                       double x,double y,unsigned char cell[4]) {
    const double t=p->time;
    if(scene.motion) switch(scene.shape){
    case 0: { // Rift: a travelling fault splits the two sides of the spine.
        double seam=x-.29*y-2*sin(.19*y);
        double gap=2.8*(1-cos(1.7*t-.055*y));
        if(fabs(seam)<gap) return 0;
        x-=copysign(gap,seam);
        y-=copysign(1.,seam)*2.5*sin(1.7*t-.055*y);
        break;
    }
    case 1: { // Moth: fold about the tilted thorax, with a delayed tip sweep.
        double u=.975*x-.224*y, v=.224*x+.975*y;
        double span=fmax(0,fabs(u)-4);
        double fold=p->stroke*(.84-.004*v);
        double dx=fold*copysign(span,u), dy=.1*p->sweep*span;
        x+=.975*dx+.224*dy;
        y+=.975*dy-.224*dx;
        break;
    }
    case 2: // Star: spin around the hub.
    case 4: { // Moon: rock slowly while drifting in a small orbit.
        if(scene.shape==4){
            x-=6*sin(.86*t);
            y-=4*sin(1.72*t);
        }
        double u=x*p->cosine+y*p->sine;
        y=y*p->cosine-x*p->sine;
        x=u;
        break;
    }
    case 3: { // Quill: a bending wave travels from the nib to the tip.
        double d=(x-y+120)/240;
        double bend=d*(7*sin(1.6*t-2*d)+2*sin(3.2*t-5*d));
        x-=bend;
        y-=bend;
        break;
    }
    case 5: { // Thorn: unfurl the lateral barbs in succession.
        double arm=fmax(0,fabs(x)-5);
        y+=arm*.16*sin(1.85*t+.044*y-.025*arm);
        break;
    }
    }

    // Bilinear sampling smooths thin tips and both glow radii. Take the
    // character from the strongest contributor, never blend the glyph IDs.
    x+=(COLS-1)*.5;
    y=y/1.5+(ROWS-1)*.5;
    if(x<0 || y<0 || x>=COLS-1 || y>=ROWS-1) return 0;
    int i=(int)x,j=(int)y;
    const unsigned char *a=grid+4*(j*COLS+i), *b=a+4*COLS;
    if(!(a[1]|a[5]|b[1]|b[5]|a[3]|a[7]|b[3]|b[7]|a[2]|a[6]|b[2]|b[6])) return 0;
    x-=i; y-=j;
    double wa=(1-x)*(1-y), wb=x*(1-y), wc=(1-x)*y, wd=x*y;
    for(int k=1;k<4;k++)
        cell[k]=wa*a[k]+wb*a[4+k]+wc*b[k]+wd*b[4+k]+.5;
    cell[0]=' ';
    if(cell[1]>5){
        double best=wa*a[1];
        cell[0]=a[0];
        if(wb*a[5]>best){best=wb*a[5];cell[0]=a[4];}
        if(wc*b[1]>best){best=wc*b[1];cell[0]=b[0];}
        if(wd*b[5]>best) cell[0]=b[4];
    }
    return 1;
}
