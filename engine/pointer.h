// Receive pointer events only on the interactive wallpaper. No keyboard,
// global hooks or polling. wl_pointer coordinates are in surface units.
#include <wayland-cursor.h>
#include <linux/input-event-codes.h>
static struct wl_seat *seat;
static uint32_t seat_id;
static struct wl_pointer *pointer;
static struct output *focus;
static struct wl_surface *cursor_surface;
static struct wl_cursor_theme *cursor_theme;

static int interactive(void){
    return (is_pet(scene.shape) || is_nature(scene.shape)) && scene.interact && scene.motion;
}
static void unfocus(void){
    if(focus){ham_release(&focus->pet);wind_leave(&focus->wind);}
    focus=NULL;
}
static void input_region(struct output *o){
    if(!o->surface) return;
    if(interactive()){
        wl_surface_set_input_region(o->surface,NULL);
    } else {
        if(o==focus) unfocus();
        struct wl_region *empty=wl_compositor_create_region(compositor);
        wl_surface_set_input_region(o->surface,empty);
        wl_region_destroy(empty);
    }
}
static void point(wl_fixed_t x,wl_fixed_t y){
    if(!focus || !interactive() || !focus->width || !focus->height) return;
    double px=wl_fixed_to_double(x)*focus->w/focus->width,py=wl_fixed_to_double(y)*focus->h/focus->height;
    if(is_nature(scene.shape)){
        wind_pointer(&focus->wind,focus->w,focus->h,px,py,now());
        return;
    }
    if(focus->pet.following) focus->next=fmin(focus->next,now()+1./frame_rate());
    ham_pointer(&focus->pet,px,py,now());
}
static void enter(void *data,struct wl_pointer *p,uint32_t serial,struct wl_surface *surface,wl_fixed_t x,wl_fixed_t y){
    (void)data;
    unfocus();
    if(!interactive() || !surface) return;
    for(int i=0;i<16;i++) if(outputs[i].surface==surface) focus=&outputs[i];
    point(x,y);
    if(!cursor_theme){
        const char *size=getenv("XCURSOR_SIZE");
        int pixels=size?atoi(size):24;
        cursor_theme=wl_cursor_theme_load(getenv("XCURSOR_THEME"),pixels>0 && pixels<=256?pixels:24,shm);
    }
    struct wl_cursor *cursor=cursor_theme?wl_cursor_theme_get_cursor(cursor_theme,"left_ptr"):NULL;
    if(!cursor || !cursor->image_count) return;
    if(!cursor_surface) cursor_surface=wl_compositor_create_surface(compositor);
    struct wl_cursor_image *image=cursor->images[0];
    wl_pointer_set_cursor(p,serial,cursor_surface,image->hotspot_x,image->hotspot_y);
    wl_surface_attach(cursor_surface,wl_cursor_image_get_buffer(image),0,0);
    wl_surface_damage(cursor_surface,0,0,image->width,image->height);
    wl_surface_commit(cursor_surface);
}
static void leave(void *data,struct wl_pointer *p,uint32_t serial,struct wl_surface *surface){
    (void)data;(void)p;(void)serial;(void)surface;
    unfocus();
}
static void motion(void *data,struct wl_pointer *p,uint32_t ms,wl_fixed_t x,wl_fixed_t y){
    (void)data;(void)p;(void)ms;
    point(x,y);
}
static void button(void *data,struct wl_pointer *p,uint32_t serial,uint32_t ms,uint32_t key,uint32_t state){
    (void)data;(void)p;(void)serial;(void)ms;
    if(focus && interactive() && is_pet(scene.shape) && (key==BTN_LEFT || key==BTN_RIGHT))
        ham_button(&focus->pet,key==BTN_RIGHT,state==WL_POINTER_BUTTON_STATE_PRESSED,now());
}
static void axis(void *data,struct wl_pointer *p,uint32_t ms,uint32_t which,wl_fixed_t value){
    (void)data;(void)p;(void)ms;(void)which;(void)value;
}
static const struct wl_pointer_listener pointer_listener={
    .enter=enter,.leave=leave,.motion=motion,.button=button,.axis=axis
};
static void capabilities(void *data,struct wl_seat *s,uint32_t caps){
    (void)data;
    if((caps&WL_SEAT_CAPABILITY_POINTER) && !pointer){
        pointer=wl_seat_get_pointer(s);
        wl_pointer_add_listener(pointer,&pointer_listener,NULL);
    } else if(!(caps&WL_SEAT_CAPABILITY_POINTER) && pointer){
        unfocus();
        wl_pointer_destroy(pointer);
        pointer=NULL;
    }
}
// Bind v1. The seat name and pointer frame/axis extensions are not requested.
static const struct wl_seat_listener seat_listener={.capabilities=capabilities};
