// SPDX-License-Identifier: GPL-2.0-only
// Desktop test. Run from a directory with the eight uppercase shareware files.
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include "board.h"
#define WOLF_HOST_TEST
#define UPLOAD
#undef GAME_DIR
#define GAME_DIR ""
#define heap_caps_malloc(n, caps) malloc(n)
#define esp_timer_get_time() 0
#define xTaskCreatePinnedToCore(...) 1
#define pdPASS 1
#define vTaskDelay(ticks) ((void)0)
#include "wolf_disk.cpp"
#include "wolf_audio.cpp"

static int submitted, peak;
bool board_has_audio() { return true; }
void board_audio(const int16_t *p, size_t n) {
    submitted += n;
    while (n--) peak = std::max(peak, std::abs(int(*p++)));
}

// Keyboard events normally supplied by Wolf4SDL.
enum {sc_None, SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_SPACE,
      SDLK_LCTRL, SDLK_RETURN, SDLK_ESCAPE, SDLK_LSHIFT, SDLK_LALT, sc_Q, sc_E};
enum {bt_strafeleft, bt_straferight};
static int buttonscan[2], LastScan, LastASCII;
static bool Keyboard[16], playing;
static unsigned pad, ticks;
unsigned SDL_GetTicks() { return ticks; }
extern "C" unsigned wolf_pad() { return pad; }
extern "C" int wolf3d_is_ingame() { return playing; }
#include "wolf_keys.cpp"

static void input(unsigned keys, unsigned ms) {
    pad=keys;
    ticks=ms;
    cyd_native_poll_input();
}
int main() {
    assert(wolf_load());
    for (const auto &a : assets) {
        FILE *f=fopen(a.name,"rb");
        assert(f);
        int fd=wolf_open(a.name,O_RDONLY);
        assert(fd>0 && wolf_open(a.name,O_WRONLY)<0);
        unsigned char buf[1024];
        int total=0;
        for (int n; (n=wolf_read(fd,buf,sizeof buf))>0; total+=n)
            for (int i=0;i<n;i++) assert(buf[i]==getc(f));
        assert(total==a.size && getc(f)==EOF);
        assert(wolf_lseek(fd,1,SEEK_END)==-1);
        assert(!wolf_close(fd));
        fclose(f);
    }
    assert(wolf_sound());
    assert(assets[0].size==289*4);
    uint32_t offsets[289];
    memcpy(offsets,assets[0].data,sizeof offsets);
    int played=0;
    for (int i=261;i<288;i++) {
        cyd_hw_music_stop();
        cyd_hw_music_reset_opl();
        cyd_hw_music_start("",offsets[i],offsets[i+1]-offsets[i]);
        if (!song) continue;
        peak=0;
        for (int tick=0;tick<3500;tick++) render();
        assert(peak>20 && peak<32767);
        played++;
    }
    assert(played>0);
    cyd_hw_music_stop();
    uint8_t pulse[700];
    memset(pulse,190,sizeof pulse);
    peak=0;
    cyd_hw_pcm_play_channel(0,pulse,sizeof pulse);
    for (int i=0;i<70;i++) render();
    assert(peak>0 && !cyd_hw_pcm_active_channel(0));
    assert(abs(submitted-(played*5*MIX_RATE+2205))<190);
    constexpr unsigned start=64;
    input(start,0);
    assert(LastScan==SDLK_RETURN);
    playing=true;
    input(0,50);
    assert(!wolf_take_weapon_tap());
    input(start,100);
    input(0,200);
    assert(wolf_take_weapon_tap() && !wolf_take_weapon_tap());
    input(start|4|32,300);
    assert(Keyboard[SDLK_LALT] && Keyboard[SDLK_LEFT] && Keyboard[SDLK_LCTRL]);
    input(0,350);
    assert(!wolf_take_weapon_tap());
    input(start,400);
    input(start,660);
    assert(Keyboard[SDLK_LALT]);
    input(1024,700);
    assert(!wolf_take_weapon_tap() && Keyboard[sc_Q] && !Keyboard[sc_E]);
    input(2048,750);
    assert(!Keyboard[sc_Q] && Keyboard[sc_E]);
    printf("8 files verified, %d IMF tracks, PCM and control tests passed\n",played);
}
