/* Borderless SDL frame. Windows still handles move/resize and system shortcuts. */
static int frame_hover=-1, frame_pressed=-1;
enum { FRAME_MIN, FRAME_MAX, FRAME_CLOSE };
static int frame_action_at(int x,int y,int width){
    if(!win_bar||y<0||y>=win_bar||x<width-144||x>=width)return -1;
    return (x-(width-144))/48;
}
static SDL_HitTestResult SDLCALL frame_test(SDL_Window *win,const SDL_Point *at,void *context){
    (void)context;
    if(!win_bar)return SDL_HITTEST_NORMAL;
    int w,h;SDL_GetWindowSize(win,&w,&h);
    int x=at->x,y=at->y;
    Uint32 flags=PC_SDL(SDL_GetWindowFlags)(win);
    if(!(flags&SDL_WINDOW_MAXIMIZED)){
        int edge=5;
        if(y<edge)return x<edge?SDL_HITTEST_RESIZE_TOPLEFT:x>=w-edge?SDL_HITTEST_RESIZE_TOPRIGHT:SDL_HITTEST_RESIZE_TOP;
        if(y>=h-edge)return x<edge?SDL_HITTEST_RESIZE_BOTTOMLEFT:x>=w-edge?SDL_HITTEST_RESIZE_BOTTOMRIGHT:SDL_HITTEST_RESIZE_BOTTOM;
        if(x<edge)return SDL_HITTEST_RESIZE_LEFT;
        if(x>=w-edge)return SDL_HITTEST_RESIZE_RIGHT;
    }
    if(y<win_bar&&x<w-144)return SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
}
static void frame_install(void){
    __auto_type set=PC_SDL(SDL_SetWindowHitTest);
    if(!set||set(window,frame_test,NULL)<0)
        fprintf(stderr,"SDL hit testing: %s\n",SDL_GetError());
}
static void frame_command(int id){
    if(id==FRAME_MIN)PC_SDL(SDL_MinimizeWindow)(window);
    else if(id==FRAME_CLOSE)running=0;
    else if(id==FRAME_MAX){
        if(pip.active)pip_toggle();
        if(PC_SDL(SDL_GetWindowFlags)(window)&SDL_WINDOW_MAXIMIZED)
            PC_SDL(SDL_RestoreWindow)(window);
        else PC_SDL(SDL_MaximizeWindow)(window);
        refresh_device_display();
    }
}
static bool frame_event(SDL_Event *e){
    if(e->type==SDL_WINDOWEVENT){
        if(e->window.event==SDL_WINDOWEVENT_LEAVE||e->window.event==SDL_WINDOWEVENT_FOCUS_LOST)
            frame_hover=frame_pressed=-1;
        if(e->window.event==SDL_WINDOWEVENT_MAXIMIZED||e->window.event==SDL_WINDOWEVENT_RESTORED)
            refresh_device_display();
        return false;
    }
    if(!win_bar)return false;
    bool motion=e->type==SDL_MOUSEMOTION,down=e->type==SDL_MOUSEBUTTONDOWN,up=e->type==SDL_MOUSEBUTTONUP;
    if(!motion&&!down&&!up)return false;
    int x=motion?e->motion.x:e->button.x;
    int y=motion?e->motion.y:e->button.y;
    int id=frame_action_at(x,y,dev_w);
    if(id!=frame_hover)ui_anim_kick(180);
    frame_hover=id;
    if(up&&frame_pressed>=0){
        int pressed=frame_pressed;frame_pressed=-1;
        if(id==pressed&&e->button.button==SDL_BUTTON_LEFT)frame_command(id);
        return true;
    }
    if(y<win_bar){
        pc.mx=pc.my=-1;
        if(down&&e->button.button==SDL_BUTTON_LEFT){
            if(id<0&&e->button.clicks==2)frame_command(FRAME_MAX);
            else frame_pressed=id;
        }
        if(up){pc.dragging=false;sound_drag=-1;}
        return true;
    }
    if(motion)e->motion.y-=win_bar;else e->button.y-=win_bar;
    return frame_pressed>=0;
}
static void frame_draw(void){
    if(!win_bar)return;
    SDL_RenderSetScale(renderer,1,1);
    SDL_RenderSetViewport(renderer,NULL);
    rect(0,0,dev_w,win_bar,(SDL_Color){16,19,24,255});
    rect(0,win_bar-1,dev_w,1,pc_border);
    int cy=win_bar/2;
    fill_circle(22,cy,10,pc_green);
    centered("K",12,cy-9,20,17,pc_bg);
    label("K PLAYER",40,cy-10,18,pc_white,93);
    if(dev_w>510){
        rect(137,cy-8,1,16,pc_border);
        label("Global " KPLAYER_VERSION,151,cy-8,14,pc_sub,96);
    }
    if(active&&dev_w>680)centered(media_name,246,cy-9,dev_w-492,15,pc_sub);
    bool maximized=(PC_SDL(SDL_GetWindowFlags)(window)&SDL_WINDOW_MAXIMIZED)!=0;
    for(int i=0;i<3;i++){
        int left=dev_w-144+i*48,x=left+24;
        bool hot=frame_hover==i;
        if(hot){
            SDL_Color bgc=i==2?(SDL_Color){209,54,79,255}:pc_hover;
            rounded(left+3,4,42,win_bar-9,7,frame_pressed==i?mix(bgc,pc_white,.2f):bgc);
        }
        SDL_Color c=hot?pc_white:(SDL_Color){200,210,219,255};
        if(i==0)rect(x-6,cy+3,12,2,c);
        else if(i==1){
            if(maximized){
                rounded_outline(x-3,cy-7,11,11,2,c);
                rounded(x-7,cy-3,12,11,2,hot?pc_hover:pc_base);
                rounded_outline(x-7,cy-3,11,11,2,c);
            }else rounded_outline(x-6,cy-6,13,13,2,c);
        }else{
            color(c);
            for(int j=0;j<2;j++){
                SDL_RenderDrawLine(renderer,x-5+j,cy-5,x+5+j,cy+5);
                SDL_RenderDrawLine(renderer,x-5+j,cy+5,x+5+j,cy-5);
            }
        }
    }
    begin_ui_pass();
}
