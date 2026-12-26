// Older hosts accept images by path. Alternate two anonymous files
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

// The lock widget and native desktop layer share the same motion clock.
// Desktop mode 2 also mirrors the primary output for the lock transition.
static int stream_frames(const char *dir,int width,int height,int lift,int desktop,int stream,const char *studio) {
    if(lift<0 || lift>35 || width<1 || height<1 || width>32768 || height>32768) return 1;
    int watch=watch_scene(dir);
    if(watch<0) return 1;
    double scale=fmin(1.,sqrt(1920.*1080/(width*height)));
    int w=fmax(1,width*scale),h=fmax(1,height*scale);
    uint32_t *pixels=malloc(w*h*sizeof(*pixels));
    if(!pixels) return 1;
    struct pixels output={.peer=-1,.listener=-1};
    uint32_t *thumb=studio ? malloc(400*225*sizeof(*thumb)) : NULL;
    if(studio && !thumb) return 1;
    struct frame_cache cache={0};
    int crop=0;
    studio_file=studio;
    if(stream && !open_stream(&output,studio ? 400 : w,studio ? 225 : h)) return 1;
    int mirror=desktop==2 ? backdrop_fd(w,h) : -1;
    int slots[2]={-1,-1},index=0,changed=1,active=0;
    struct pollfd pf[]={{watch,POLLIN,0},{STDOUT_FILENO,0,0},{-1,POLLIN,0}};
    double start=now(),next=start,entered=start;
    int target=0,first=0,returned=0,from=0,last_lift=-1;
    for(;;){
        double time=now();
        if(changed){
            cache.valid=0;cache.hamster.w=0;
            if(!active) {entered=time;first=1;}
            active=studio ? read_studio(studio,time-start,&crop) : read_scene(&start);
            // Leave room for the clock without clipping larger shapes.
            target=scene.shape==6 ? 0 : (int)(h*.01*fmin(lift,fmax(0,49-.52*scene.size)));
            if(!active && (desktop || studio)) return 0;
            if(!active) puts("off");
            else if(first && stream) printf("socket %s\n",address.sun_path);
            next=time;
            changed=0;
        }
        if(returned){
            returned=0;
            from=(int)round(h*return_height());
            entered=next=time;
        }
        int delay=-1;
        int writable=!stream || output.requested;
        if(active && writable && time>=next){
            if(first && stream) entered=time;
            int rising=set_slide(time-entered,from,target);
            if(rising){cache.valid=0;cache.hamster.w=0;}
            draw(pixels,w,h,fmax(0,time-start),rising ? NULL : &cache);
            if(mirror>=0 && (index==0 || !animated())){
                ssize_t size=(ssize_t)w*h*4;
                if(pwrite(mirror,pixels,size,56)!=size) return 1;
                if(first) printf("backdrop %s\n",backdrop_path);
            }
            int wait_ms=rising ? (first ? 250 : 50) : 0;
            if(stream){
                if(studio) studio_frame(pixels,w,h,crop,thumb);
                if(!send_frame(&output,studio ? thumb : pixels)) continue;
                if(first && desktop) puts("ready");
                if(!desktop && !studio && (first || last_lift!=scene.lift)){
                    last_lift=scene.lift;
                    printf("lift %.9f\n",(double)last_lift/h);
                }
            } else if(!lock_frame(&slots[index],pixels,w,h,wait_ms)) return 1;
            if(first){
                first=0;
                entered=next=time=now();
            }
            index^=1;
            // Uploading each frame also costs shell UI time.
            double period=1./(rising ? SLIDE_FPS : fmin(frame_rate(),studio ? 10 : 30));
            next=(rising || animated()) ? fmax(next+period,time) : INFINITY;
        }
        if(active && (!stream || output.requested) && isfinite(next)) delay=fmax(0,ceil((next-now())*1000));
        pf[2].fd=output.peer>=0 ? output.peer : output.listener;
        int result=poll(pf,3,delay);
        if(result<0 && errno==EINTR) continue;
        if(result<0 || pf[1].revents) return 1;
        if(pf[2].revents) receive_stream(&output,&next);
        if(pf[0].revents&POLLIN) changed=scene_changed(watch,studio ? studio : "scene",0,desktop,&returned);
    }
}
