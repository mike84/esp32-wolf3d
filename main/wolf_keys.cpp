// SPDX-License-Identifier: GPL-2.0-only
#ifndef WOLF_HOST_TEST
#include "wl_def.h"
#endif
extern "C" unsigned wolf_pad();
extern "C" int wolf3d_is_ingame();
static unsigned last;
static bool nextWeapon;
bool wolf_take_weapon_tap(){
    bool tap=nextWeapon;
    nextWeapon=false;
    return tap;
}
static unsigned start_action(unsigned k,bool playing,uint32_t now){
    constexpr unsigned start=1u<<6,sideways=4|8,strafe=1u<<9;
    static bool down,held,blocked;
    static uint32_t since;
    if(!playing){
        down=held=nextWeapon=false;
        blocked=(k&start)!=0;
        return k;
    }
    if(!(k&start)){
        if(down&&!held&&now-since<250)nextWeapon=true;
        blocked=down=held=false;
    }else if(!blocked){
        if(!down){since=now;down=true;}
        if((k&sideways)||now-since>=250)held=true;
        if(held)k|=strafe;
    }
    return k&~start;
}
extern "C" void cyd_native_clear_keys(){last=0;}
extern "C" void cyd_native_poll_input(){
    const int map[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,SDLK_SPACE,SDLK_LCTRL,SDLK_RETURN,SDLK_ESCAPE,SDLK_LSHIFT,SDLK_LALT,sc_Q,sc_E};
    bool playing=wolf3d_is_ingame();
    unsigned k=start_action(wolf_pad(),playing,SDL_GetTicks());
    if(!playing)k&=0x3ff;
    buttonscan[bt_strafeleft]=sc_Q;
    buttonscan[bt_straferight]=sc_E;
    for(unsigned i=0;i<sizeof(map)/sizeof(*map);i++){
        if(!((k^last)&(1u<<i)))continue;
        int key=map[i];
        bool down=k&(1u<<i);
        Keyboard[key]=down;
        if(down){LastScan=key;if(i==6)LastASCII=13;}
        else if(LastScan==key)LastScan=sc_None;
    }
    last=k;
}
