// Render at the desktop grid density before reducing the image. Drawing at
// thumbnail resolution would change both the glyphs and the silhouette.
static void thumbnail(const uint32_t *pixels,int w,int h,int crop,uint32_t *dest,int tw,int th,int stride) {
    int ox=(w-tw)/2,oy=(h-th)/2;
    if(crop && is_pet(scene.shape)){
        ox=ham_limit(round(runner->x)-tw/2,0,w-tw);
        oy=ham_limit(round(runner->y)-th/2,0,h-th);
    }
    if(crop && is_reef(scene.shape) && scene.custom_sky){
        ox=ham_limit(reef_x-tw/2,0,w-tw);
        oy=ham_limit(reef_y-th/2,0,h-th);
    }
    for(int y=0;y<th;y++){
        uint32_t *row=dest+y*stride;
        int top=crop?oy+y:y*h/th, bottom=crop?top+1:(y+1)*h/th;
        for(int x=0;x<tw;x++){
            int left=crop?ox+x:x*w/tw, right=crop?left+1:(x+1)*w/tw;
            int n=(right-left)*(bottom-top),r=n/2,g=n/2,b=n/2;
            for(int j=top;j<bottom;j++) for(int i=left;i<right;i++){
                unsigned p=pixels[j*w+i];
                r+=p>>16;g+=(p>>8)&255;b+=p&255;
            }
            row[x]=0xff000000|rgb(r/n,g/n,b/n);
        }
    }
}
