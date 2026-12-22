// SPDX-License-Identifier: GPL-2.0-only
#include "board.h"
#include "esp_system.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstring>

extern bool wolf_load();
extern bool wolf_sound();
static uint16_t palette[256];

extern "C" {
int wolf_main(int, char **);
void cyd_wolf3d_status(const char *) {}
void cyd_wolf3d_fatal(const char *message) {
    if (message && !strcmp(message, "Wolf3D exited")) esp_restart();
    ESP_LOGE("wolf", "%s", message ? message : "Fatal error");
    board_error(2);
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
}

unsigned wolf_pad() {
    // Input bit order is consumed by wolf_keys.cpp.
    const unsigned map[] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_A, KEY_B,
                            KEY_START, KEY_MENU, 0, KEY_STRAFE, KEY_L, KEY_R};
    unsigned raw = board_keys(), result = 0;
    for (unsigned i = 0; i < sizeof(map)/sizeof(map[0]); i++)
        if (raw & map[i]) result |= 1u << i;
    return result;
}
void cyd_set_palette(const uint8_t *rgb, int first, int n) {
    if (first < 0 || !rgb) return;
    for (int i=0; i<n && first+i<256; i++, rgb+=3) {
        uint16_t color = ((rgb[0]&248)<<8) | ((rgb[1]&252)<<3) | (rgb[2]>>3);
        palette[first+i] = __builtin_bswap16(color);
    }
}
void cyd_present_indexed(const uint8_t *pixels, int w, int h, int pitch) {
    if (pixels && w==320 && h==200 && pitch>=w)
        board_present(pixels, palette, pitch);
}
void cyd_hw_rgb_flash_state(int,int) {}
void cyd_hw_rgb_flash_kind(int,int) {}
void cyd_send_face_sprite(const uint8_t*,int,int) {}
void cyd_poll_touch_controls() {}

void app_main() {
    if (!board_init()) {
        board_error(1);
        return;
    }
    if (!wolf_load()) {
        ESP_LOGE("wolf", "Check " GAME_DIR " and available PSRAM");
        board_error(2);
        return;
    }
    if (!wolf_sound()) cyd_wolf3d_fatal("Audio startup failed");
    char name[]="wolf3d", fast[]="--nowait";
    char *args[]={name,fast,nullptr};
    wolf_main(2,args);
    esp_restart();
}
}
