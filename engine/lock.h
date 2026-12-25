// The lock widget only accepts images by path. Alternate two anonymous files
// so Noctalia sees a changed path. Swap in a complete BMP atomically: a slow
// reader keeps the old inode until it finishes, even after the slot is reused.
static int lock_frame(int *slot,uint32_t *pixels,int w,int h,int wait_ms) {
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
    char path[64];
    snprintf(path,sizeof path,"/proc/%d/fd/%d",getpid(),*slot);
    // Pace the rise to the shell. If two paths arrive before it opens
    // either, the second looks identical to the last displayed frame.
    int opened=wait_ms ? inotify_init1(IN_CLOEXEC|IN_NONBLOCK) : -1;
    if(opened>=0 && inotify_add_watch(opened,path,IN_OPEN)<0){
        close(opened);
        opened=-1;
    }
    int ok=printf("%s %.9f\n",path,(double)scene.lift/h)>0;
    if(opened>=0){
        struct pollfd event={opened,POLLIN,0};
        if(ok) poll(&event,1,wait_ms);
        close(opened);
    }
    return ok;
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
    double start=now(),next=start,entered=start;
    int target=0,first=0;
    for(;;){
        double time=now();
        if(changed){
            if(!active) {entered=time;first=1;}
            active=read_scene(&start);
            // Leave room for the clock without clipping larger shapes.
            target=scene.shape==6 ? 0 : (int)(h*.01*fmin(lift,fmax(0,49-.52*scene.size)));
            if(!active) puts("off");
            next=time;
            changed=0;
        }
        int delay=-1;
        if(active && time>=next){
            int rising=set_slide(time-entered,0,target);
            draw(pixels,w,h,fmax(0,time-start),NULL);
            int wait_ms=rising ? (first ? 250 : 50) : 0;
            if(!lock_frame(&slots[index],pixels,w,h,wait_ms)) return 1;
            if(first){
                first=0;
                entered=next=time=now();
            }
            index^=1;
            // Decoding and uploading each frame also costs shell UI time.
            double period=1./(rising ? SLIDE_FPS : fmin(scene.fps,30));
            next=(rising || animated()) ? fmax(next+period,time) : INFINITY;
        }
        if(active && isfinite(next)) delay=fmax(0,ceil((next-now())*1000));
        int result=poll(pf,2,delay);
        if(result<0 && errno==EINTR) continue;
        if(result<0 || pf[1].revents) return 1;
        if(pf[0].revents&POLLIN) changed=scene_changed(watch,0,0);
    }
}
