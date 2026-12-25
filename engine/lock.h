// The lock widget only accepts images by path. Alternate two anonymous files
// so Noctalia sees a changed path. Swap in a complete BMP atomically: a slow
// reader keeps the old inode until it finishes, even after the slot is reused.
static int lock_frame(int *slot,uint32_t *pixels,int w,int h) {
    int fd=memfd_create("asciispace-lock",MFD_CLOEXEC);
    if(fd<0) return 0;
    size_t bytes=w*h*4;
    uint32_t header[]={54+bytes,0,54,40,w,-h,0x200001,0,bytes,0,0,0,0};
    for(int i=0;i<w*h;i++) pixels[i]|=0xff000000;
    if(write(fd,"BM",2)!=2 || write(fd,header,sizeof header)!=sizeof header ||
       write(fd,pixels,bytes)!=(ssize_t)bytes) return 0;
    if(*slot<0) *slot=fd;
    else {
        if(dup2(fd,*slot)<0) return 0;
        close(fd);
    }
    return printf("/proc/%d/fd/%d\n",getpid(),*slot)>0;
}

static int lock_frames(const char *dir,int width,int height,int lift) {
    if(lift<0 || lift>35 || width<1 || height<1 || width>32768 || height>32768) return 1;
    int watch=watch_scene(dir);
    if(watch<0) return 1;
    double scale=fmin(1.,sqrt(1920.*1080/(width*height)));
    int w=fmax(1,width*scale),h=fmax(1,height*scale);
    uint32_t *pixels=malloc(w*h*sizeof(*pixels));
    if(!pixels) return 1;
    int slots[2]={-1,-1},index=0,changed=1,active=0;
    struct pollfd pf[]={{watch,POLLIN,0},{STDOUT_FILENO,0,0}};
    double start=now(),next=start;
    for(;;){
        double time=now();
        if(changed){
            active=read_scene(time-start);
            // Leave room for the clock without clipping larger shapes.
            scene.lift=h*.01*fmin(lift,fmax(0,49-.52*scene.size));
            if(!active) puts("off");
            next=time;
            changed=0;
        }
        int delay=-1;
        if(active && time>=next){
            draw(pixels,w,h,time-start,NULL);
            if(!lock_frame(&slots[index],pixels,w,h)) return 1;
            index^=1;
            // Decoding and uploading each frame also costs shell UI time.
            double period=1./fmin(scene.fps,24);
            next=animated() ? fmax(next+period,time) : INFINITY;
        }
        if(active && animated()) delay=fmax(0,ceil((next-now())*1000));
        int result=poll(pf,2,delay);
        if(result<0 && errno==EINTR) continue;
        if(result<0 || pf[1].revents) return 1;
        if(pf[0].revents&POLLIN) changed=scene_changed(watch,0);
    }
}
