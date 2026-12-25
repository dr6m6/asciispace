// Noctalia pixel stream v1. One consumer, one sealed RGBA buffer. The
// previous frame belongs to the shell until its next REQUEST arrives.
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <signal.h>
struct pixels {
    int listener,peer,fd,hello,requested,w,h;
    uint32_t *rgba;
};
static struct sockaddr_un address={.sun_family=AF_UNIX};
static char socket_dir[sizeof address.sun_path];
// Panel close normally removes the file. Shell shutdown can skip onClose.
static const char *studio_file;

static void cleanup_stream(void) {
    if(studio_file) unlink(studio_file);
    if(address.sun_path[0]) unlink(address.sun_path);
    if(socket_dir[0]) rmdir(socket_dir);
}
static void terminate_stream(int sig) {
    cleanup_stream();
    remove_backdrop();
    _exit(128+sig);
}
static int open_stream(struct pixels *p,int w,int h) {
    const char *runtime=getenv("XDG_RUNTIME_DIR");
    if(!runtime || *runtime!='/' || w>4096 || h>4096) return 0;
    if(snprintf(socket_dir,sizeof socket_dir,"%s/as-XXXXXX",runtime)>=(int)sizeof socket_dir-2 ||
       !mkdtemp(socket_dir)) return 0;
    atexit(cleanup_stream);
    signal(SIGTERM,terminate_stream);
    signal(SIGPIPE,SIG_IGN);
    strcpy(address.sun_path,socket_dir);
    strcat(address.sun_path,"/s");
    p->listener=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
    if(p->listener<0 || bind(p->listener,(struct sockaddr*)&address,sizeof address) ||
       listen(p->listener,1)) return 0;
    p->fd=memfd_create("asciispace-rgba",MFD_ALLOW_SEALING|MFD_CLOEXEC);
    if(p->fd<0 || ftruncate(p->fd,w*h*4) ||
       fcntl(p->fd,F_ADD_SEALS,F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL)<0) return 0;
    p->rgba=mmap(NULL,w*h*4,PROT_WRITE|PROT_READ,MAP_SHARED,p->fd,0);
    p->w=w;
    p->h=h;
    return p->rgba!=MAP_FAILED;
}
static int send_buffer(struct pixels *p) {
    uint32_t buffer[]={1,0,p->w,p->h};
    struct iovec vec={buffer,sizeof buffer};
    union { struct cmsghdr align; char data[CMSG_SPACE(sizeof(int))]; } control={0};
    struct msghdr msg={.msg_iov=&vec,.msg_iovlen=1,
        .msg_control=control.data,.msg_controllen=sizeof control.data};
    struct cmsghdr *c=CMSG_FIRSTHDR(&msg);
    c->cmsg_level=SOL_SOCKET;
    c->cmsg_type=SCM_RIGHTS;
    c->cmsg_len=CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(c),&p->fd,sizeof p->fd);
    return sendmsg(p->peer,&msg,MSG_NOSIGNAL)==sizeof buffer;
}
static void disconnect_stream(struct pixels *p) {
    if(p->peer>=0) close(p->peer);
    p->peer=-1;
    p->hello=p->requested=0;
}
static void receive_stream(struct pixels *p,double *next) {
    if(p->peer<0){
        p->peer=accept4(p->listener,NULL,NULL,SOCK_NONBLOCK|SOCK_CLOEXEC);
        struct ucred peer;
        socklen_t len=sizeof peer;
        if(p->peer>=0 && (getsockopt(p->peer,SOL_SOCKET,SO_PEERCRED,&peer,&len) ||
                          peer.uid!=geteuid())) disconnect_stream(p);
        return;
    }
    uint32_t m[2];
    if(recv(p->peer,m,sizeof m,MSG_TRUNC)==sizeof m){
        if(!p->hello && m[0]==1 && m[1]==1 && send_buffer(p)){
            p->hello=1;
            *next=now();
            return;
        }
        if(p->hello && !p->requested && m[0]==2 && !m[1]){
            p->requested=1;
            return;
        }
    }
    disconnect_stream(p);
}
static int send_frame(struct pixels *p,const uint32_t *image) {
    for(int i=0;i<p->w*p->h;i++){
        uint32_t v=image[i];
        // Desktop frames are XRGB, thumbnails are ARGB. Drop the high byte
        // before swapping red and blue so alpha cannot leak into green.
        p->rgba[i]=0xff000000|(v&0xff00)|((v&255)<<16)|((v>>16)&255);
    }
    uint32_t frame[]={2,0};
    p->requested=0;
    if(send(p->peer,frame,sizeof frame,MSG_NOSIGNAL)==sizeof frame) return 1;
    disconnect_stream(p);
    return 0;
}
