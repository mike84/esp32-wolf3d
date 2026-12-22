// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
// Logical bits also match the A0..A7, B0..B2 wiring on the cabinet.
enum {
    KEY_MENU = 1, KEY_DOWN = 2, KEY_VOLUME = 4, KEY_UP = 8,
    KEY_LEFT = 16, KEY_RIGHT = 32, KEY_START = 64, KEY_B = 128,
    KEY_A = 256, KEY_L = 512, KEY_R = 1024, KEY_STRAFE = 2048
};
#define GAME_DIR "/card/roms/wolf3d/"
#define MIX_RATE 22050
bool board_init(void);
void board_present(const uint8_t *pixels, const uint16_t *palette, int pitch);
unsigned board_keys(void);
bool board_has_audio(void);
void board_audio(const int16_t *mono, size_t count);
void board_error(int code);
#ifdef __cplusplus
}
#endif
