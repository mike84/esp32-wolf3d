// SPDX-License-Identifier: GPL-2.0-only
// Wolf3D IMF music and digitized sounds, mixed at the board's 22050 Hz rate.
#include "board.h"
#ifndef WOLF_HOST_TEST
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif
#include <mutex>
#include <cstring>
extern "C" {
#include "fmopl.h"
volatile bool cyd_music_active=false;
volatile uint8_t cyd_music_volume=128;
}
extern const uint8_t* wolf_audio_bank(int&);
static std::mutex guard;
using Lock=std::lock_guard<std::mutex>;
static FM_OPL *opl;
static const uint8_t *song;
static int size,pos,waitTicks;
static constexpr unsigned rate=MIX_RATE;
static struct Voice {
    uint8_t data[8192];
    unsigned len,index,phase,volume=192;
} voices[2];
static uint8_t speaker[2048];
static unsigned speakerLen,step,divider,tone,phase;
static int le16(const uint8_t *p){return p[0]+256*p[1];}
static void reg(int r,int v){OPLWrite(opl,0,r);OPLWrite(opl,1,v);}
extern "C" {
uint32_t cyd_hw_millis(){return esp_timer_get_time()/1000;}
void cyd_hw_tone_init(){}
void ensureOplTask(){} // Started by wolf_sound before entering the engine.
void cyd_hw_tone(uint16_t f){Lock l(guard);tone=f;}
void cyd_hw_audio_volume_channel(uint8_t i,uint8_t v){Lock l(guard);if(i<2)voices[i].volume=v;}
void cyd_hw_pcm_play_segments_channel(uint8_t i,const uint8_t **p,const uint32_t *n,uint8_t count){
    if(i>=2)return;
    Lock l(guard);
    auto &v=voices[i]; v.len=v.index=v.phase=0;
    for(int j=0;j<count;j++){
        if(n[j]>sizeof(v.data)-v.len)break;
        memcpy(v.data+v.len,p[j],n[j]);v.len+=n[j];
    }
}
void cyd_hw_pcm_play_channel(uint8_t i,const uint8_t*p,uint32_t n){
    cyd_hw_pcm_play_segments_channel(i,&p,&n,1);
}
bool cyd_hw_pcm_active_channel(uint8_t i){Lock l(guard);return i<2&&voices[i].index<voices[i].len;}
void cyd_hw_pcm_stop_channel(uint8_t i){Lock l(guard);if(i<2)voices[i].len=0;}
void cyd_hw_pc_speaker_play(const uint8_t *p,uint32_t n){
    if(n>sizeof(speaker))return;
    Lock l(guard);memcpy(speaker,p,n);speakerLen=n;step=divider=0;
}
bool cyd_hw_pc_speaker_active(){Lock l(guard);return step<speakerLen;}
void cyd_hw_pc_speaker_stop(){Lock l(guard);speakerLen=tone=0;}
void cyd_hw_music_stop(){
    Lock l(guard);cyd_music_active=false;song=nullptr;
    for(int i=0;i<9;i++)reg(0xb0+i,0);
}
void cyd_hw_music_clear_buffer(){}
void cyd_hw_music_reset_opl(){
    Lock l(guard);
    for(int r=1;r<=245;r++)reg(r,0);
    reg(1,32);
}
void cyd_hw_music_volume(uint8_t v){Lock l(guard);cyd_music_volume=v;}
void cyd_hw_music_start(const char*,int32_t start,int32_t len){
    int total=0;
    auto data=wolf_audio_bank(total);
    if(start<0||len<6||len>total||start>total-len)return;
    int n=le16(data+start);
    // WL1 chunks have a byte count followed by IMF events and metadata.
    if(!n||n%4||n>len-2)return;
    Lock l(guard);
    song=data+start+2;size=n;pos=waitTicks=0;
    cyd_music_active=true;
}
}
static void render(){
    static unsigned fraction;
    fraction+=rate;
    int count=fraction/700;
    fraction%=700;
    int16_t samples[32]={};
    // Six 700 Hz ticks produce 189 mono frames at 22050 Hz.
    static_assert(rate == 22050);
    static int16_t frames[192];
    static int used;
    {
        Lock l(guard);
        if(cyd_music_active&&song){
            for(int budget=size/4;!waitTicks && budget--;){
                auto p=song+pos;
                reg(p[0],p[1]);waitTicks=le16(p+2);
                pos+=4;if(pos==size)pos=0;
            }
            if(waitTicks)--waitTicks;
            YM3812UpdateOne(opl,samples,count);
        }
        for(int i=0;i<count;i++){
            int x=int(samples[i])*cyd_music_volume/128;
            for(auto &v:voices)if(v.index<v.len){
                x+=(int(v.data[v.index])-128)*int(v.volume)/2;
                v.phase+=7000;
                if(v.phase>=rate){v.phase-=rate;++v.index;}
            }
            unsigned hz=tone;
            if(step<speakerLen){
                unsigned s=speaker[step];hz=s?1193180/(60*s):0;
                if((divider+=140)>=rate){divider-=rate;++step;}
            }
            if(hz){phase=(phase+hz)%rate;x+=phase<rate/2?1200:-1200;}
            int16_t v=x>32767?32767:x<-32768?-32768:x;
            frames[used++]=v;
        }
    }
    if(used>=189){
        if(board_has_audio()) board_audio(frames,used);
        else vTaskDelay(pdMS_TO_TICKS(9));
        used=0;
    }
}
static void play(void*){for(;;)render();}
bool wolf_sound(){
    opl=OPLCreate(3579545,rate);
    return opl&&xTaskCreatePinnedToCore(play,"wolf_audio",8192,nullptr,4,nullptr,1)==pdPASS;
}
