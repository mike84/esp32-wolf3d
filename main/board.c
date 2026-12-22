// SPDX-License-Identifier: GPL-2.0-only
#include "board.h"
#include "pins.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "board";
enum { WIDTH = 320, HEIGHT = 200, STRIP = 10 };
static spi_device_handle_t panel;
static uint16_t *lines[2];
static atomic_int volume = 1;
static int64_t overlay_until;
static bool audio_ready;

static void output(int pin, int value) {
    if (pin < 0) return;
    ESP_ERROR_CHECK(gpio_set_level(pin, value));
    ESP_ERROR_CHECK(gpio_set_direction(pin, GPIO_MODE_OUTPUT));
}

static void send_bytes(int dc, const uint8_t *bytes, size_t n) {
    gpio_set_level(LCD_DC, dc);
    spi_transaction_t tx = { .length = n * 8, .tx_buffer = bytes };
    ESP_ERROR_CHECK(spi_device_polling_transmit(panel, &tx));
}

static void write_reg(uint8_t cmd, const uint8_t *args, size_t n) {
    send_bytes(0, &cmd, 1);
    if (n) send_bytes(1, args, n);
}

#define LCD(cmd, ...) do { \
    const uint8_t data[] = {__VA_ARGS__}; \
    write_reg(cmd, data, sizeof(data)); \
} while (0)

static void window(int y, int h) {
    LCD(0x2a, 0, 0, 1, 63);
    LCD(0x2b, 0, y, 0, y+h-1);
    LCD(0x2c);
    gpio_set_level(LCD_DC, 1);
}

static void screen_init(void) {
    output(LCD_BACKLIGHT, !LCD_BACKLIGHT_ON);
    output(LCD_DC, 0);
    if (LCD_RESET >= 0) {
        output(LCD_RESET, 0);
        vTaskDelay(pdMS_TO_TICKS(20));
        output(LCD_RESET, 1);
        vTaskDelay(pdMS_TO_TICKS(120));
    }
    spi_bus_config_t bus = {
        .mosi_io_num = LCD_MOSI, .miso_io_num = -1, .sclk_io_num = LCD_CLK,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = WIDTH*STRIP*2
    };
    spi_device_interface_config_t dev = {
        .clock_speed_hz = LCD_HZ, .spics_io_num = LCD_CS, .queue_size = 2,
        .flags = SPI_DEVICE_NO_DUMMY
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &panel));
    for (int i=0; i<2; i++) {
        lines[i] = heap_caps_calloc(WIDTH*STRIP, 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
        ESP_ERROR_CHECK(lines[i] ? ESP_OK : ESP_ERR_NO_MEM);
    }
    LCD(0x01);
    vTaskDelay(pdMS_TO_TICKS(150));
#ifndef WOLF_GENERIC
    // Freenove 2.8-inch ILI9341 power, timing and gamma settings.
    LCD(0xcf, 0x00, 0xc3, 0x30);
    LCD(0xed, 0x64, 0x03, 0x12, 0x81);
    LCD(0xe8, 0x85, 0x00, 0x78);
    LCD(0xcb, 0x39, 0x2c, 0x00, 0x34, 0x02);
    LCD(0xf7, 0x20);
    LCD(0xea, 0, 0);
    LCD(0xc0, 0x1b);
    LCD(0xc1, 0x12);
    LCD(0xc5, 0x32, 0x3c);
    LCD(0xc7, 0x91);
    LCD(0xb1, 0x00, 0x10);
    LCD(0xb6, 0x0a, 0xa2);
    LCD(0xf2, 0);
    LCD(0x26, 1);
    LCD(0xe0, 15,49,43,12,14,8,78,241,55,7,16,3,14,9,0);
    LCD(0xe1, 0,14,20,3,17,7,49,193,72,8,15,12,49,54,15);
#endif
    LCD(0x36, LCD_MADCTL);
    LCD(0x3a, 0x55);
    LCD(LCD_INVERT ? 0x21 : 0x20);
    LCD(0x11);
    vTaskDelay(pdMS_TO_TICKS(120));
    window(0, 240);
    for (int i=0; i<240/STRIP; i++)
        send_bytes(1, (const uint8_t *)lines[0], WIDTH*STRIP*2);
    LCD(0x29);
    output(LCD_BACKLIGHT, LCD_BACKLIGHT_ON);
}

void board_present(const uint8_t *pixels, const uint16_t *palette, int pitch) {
    spi_transaction_t tx[2] = {0};
    spi_transaction_t *done;
    bool overlay = esp_timer_get_time() < overlay_until;
    window(20, HEIGHT);
    // Fill the next strip while SPI sends the preceding one. Return only
    // once both DMA buffers are idle so the game can reuse its canvas.
    for (int y=0; y<HEIGHT; y+=STRIP) {
        int i = (y / STRIP) & 1;
        uint16_t *dst = lines[i];
        for (int row=0; row<STRIP; row++, pixels+=pitch)
            for (int x=0; x<WIDTH; x++) dst[row*WIDTH+x] = palette[pixels[x]];
        if (overlay && y==0) {
            int level = atomic_load(&volume);
            for (int row=1; row<9; row++)
                for (int x=0; x<60; x++)
                    dst[row*WIDTH+130+x] = x%20 < 18 && x/20 < level ? 0xffff : (level ? 0 : 0x00f8);
        }
        if (y) ESP_ERROR_CHECK(spi_device_get_trans_result(panel, &done, portMAX_DELAY));
        tx[i].length = WIDTH*STRIP*16;
        tx[i].tx_buffer = dst;
        ESP_ERROR_CHECK(spi_device_queue_trans(panel, &tx[i], portMAX_DELAY));
    }
    ESP_ERROR_CHECK(spi_device_get_trans_result(panel, &done, portMAX_DELAY));
}

void board_error(int code) {
    // The serial console gives the detailed error. Red = board, amber = data.
    window(0, 240);
    for (int i=0; i<WIDTH*STRIP; i++) lines[0][i] = code == 1 ? 0x00f8 : 0x00fc;
    for (int i=0; i<240/STRIP; i++)
        send_bytes(1, (const uint8_t *)lines[0], WIDTH*STRIP*2);
}

static esp_err_t mount_sd(void) {
    sdmmc_card_t *card;
    esp_vfs_fat_mount_config_t cfg = { .format_if_mount_failed = false, .max_files = 8 };
#if USE_SD_SPI
    spi_bus_config_t bus = {
        .mosi_io_num=SD_CMD, .miso_io_num=SD_D0, .sclk_io_num=SD_CLK,
        .quadwp_io_num=-1, .quadhd_io_num=-1
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI3_HOST;
    sdspi_device_config_t dev = SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.host_id = SPI3_HOST;
    dev.gpio_cs = SD_CS;
    return esp_vfs_fat_sdspi_mount("/card", &host, &dev, &cfg, &card);
#else
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.flags &= ~(SDMMC_HOST_FLAG_8BIT | SDMMC_HOST_FLAG_4BIT | SDMMC_HOST_FLAG_DDR);
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;
    slot.clk = SD_CLK;
    slot.cmd = SD_CMD;
    slot.d0 = SD_D0;
    slot.d1 = slot.d2 = slot.d3 = GPIO_NUM_NC;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    return esp_vfs_fat_sdmmc_mount("/card", &host, &slot, &cfg, &card);
#endif
}

#if USE_EXPANDER || (ENABLE_AUDIO && USE_ES8311)
static i2c_master_bus_handle_t bus;

static i2c_master_dev_handle_t attach(uint8_t addr) {
    i2c_device_config_t cfg = { .device_address=addr, .scl_speed_hz=100000 };
    i2c_master_dev_handle_t dev;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &cfg, &dev));
    return dev;
}
#endif

#if USE_EXPANDER
static i2c_master_dev_handle_t pad;
static esp_err_t pulls(void) {
    const uint8_t cfg[] = {0x0c, 0xff, 0xff};
    return i2c_master_transmit(pad, cfg, sizeof(cfg), 30);
}
#else
static const int buttons[] = BUTTON_PINS;
_Static_assert(sizeof(buttons)/sizeof(buttons[0]) == 11, "Check BUTTON_PINS");
#endif

static unsigned raw_keys(void) {
#if USE_EXPANDER
    uint8_t addr = 0x12, bits[2];
    if (i2c_master_transmit_receive(pad, &addr, 1, bits, 2, 30) != ESP_OK) {
        pulls();
        return 0;
    }
    return ~(bits[0] | (bits[1] << 8)) & 0x7ff;
#else
    unsigned keys = 0;
    for (int i=0; i<11; i++)
        if (buttons[i]>=0 && !gpio_get_level(buttons[i])) keys |= 1u << i;
    return keys;
#endif
}

unsigned board_keys(void) {
    static bool volume_down;
    static unsigned combo;
    static int64_t next_poll;
    static unsigned last_keys;
    int64_t now = esp_timer_get_time();
    if (now < next_poll) return last_keys;
    next_poll = now + 8000;
    unsigned keys = raw_keys();
    bool down = (keys & KEY_VOLUME) != 0;
    if (down && !combo) combo = keys & KEY_A ? KEY_A : keys & KEY_B;
    if (volume_down && !down && !combo) {
        volume = (volume+1) % 4;
        overlay_until = now + 1200000;
        ESP_LOGI(TAG, "Volume %d/3", (int)volume);
    }
    volume_down = down;
    if (combo) {
        bool held = keys & combo;
        keys &= ~(KEY_A | KEY_B);
        if (down && held) keys |= combo == KEY_A ? KEY_STRAFE : KEY_MENU;
        if (!down && !held) combo = 0;
    }
    last_keys = keys;
    return keys;
}

#if ENABLE_AUDIO
static i2s_chan_handle_t tx_audio;
#if USE_ES8311
static bool codec_init(void) {
    // Slave, 256x master clock, 16-bit Philips I2S, 22.05 kHz, unity DAC.
    i2c_master_dev_handle_t codec = attach(0x18);
    static const uint8_t setup[][2] = {
        {0x00,0x1f}, {0x00,0x00}, {0x00,0x80}, {0x01,0x3f},
        {0x02,0x00}, {0x03,0x10}, {0x04,0x10}, {0x05,0x00},
        {0x06,0x03}, {0x07,0x00}, {0x08,0xff}, {0x09,0x0c},
        {0x0a,0x0c}, {0x0d,0x01}, {0x0e,0x02}, {0x12,0x00},
        {0x13,0x10}, {0x1c,0x6a}, {0x37,0x08}, {0x32,0xbf}, {0x31,0x00}
    };
    for (size_t i=0; i<sizeof(setup)/2; i++) {
        if (i2c_master_transmit(codec, setup[i], 2, 50) != ESP_OK) return false;
        if (i==0) vTaskDelay(pdMS_TO_TICKS(20));
    }
    output(AMP_ENABLE, AMP_ON);
    return true;
}
#endif

static bool audio_init(void) {
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = 4;
    channel.dma_frame_num = 256;
    channel.auto_clear = true;
    i2s_std_config_t cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(MIX_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
#if USE_ES8311
            .mclk = I2S_MCLK_PIN,
#else
            .mclk = I2S_GPIO_UNUSED,
#endif
            .bclk = I2S_BCLK_PIN, .ws = I2S_WS_PIN, .dout = I2S_DATA_PIN, .din = I2S_GPIO_UNUSED
        }
    };
    if (i2s_new_channel(&channel, &tx_audio, NULL) != ESP_OK ||
        i2s_channel_init_std_mode(tx_audio, &cfg) != ESP_OK ||
        i2s_channel_enable(tx_audio) != ESP_OK) return false;
#if USE_ES8311
    return codec_init();
#else
    return true;
#endif
}
#endif

bool board_has_audio(void) { return audio_ready; }

void board_audio(const int16_t *mono, size_t count) {
#if ENABLE_AUDIO
    static const int gains[] = {0,16,41,256};
    int gain = gains[atomic_load(&volume)];
    int16_t stereo[512];
    while (count) {
        size_t n = count > 256 ? 256 : count;
        for (size_t i=0; i<n; i++) {
            stereo[2*i] = stereo[2*i+1] = *mono++ * gain / 256;
        }
        size_t written;
        if (i2s_channel_write(tx_audio, stereo, n*4, &written, 100) != ESP_OK)
            vTaskDelay(pdMS_TO_TICKS(10));
        count -= n;
    }
#endif
}

bool board_init(void) {
#if ENABLE_AUDIO && USE_ES8311
    output(AMP_ENABLE, !AMP_ON);
#endif
    screen_init();
    esp_err_t err = mount_sd();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SD mount failed: %s", esp_err_to_name(err));
        return false;
    }
#if USE_EXPANDER || (ENABLE_AUDIO && USE_ES8311)
    i2c_master_bus_config_t cfg = { .i2c_port=0, .sda_io_num=I2C_SDA, .scl_io_num=I2C_SCL,
        .clk_source=I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt=7, .flags.enable_internal_pullup=1 };
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &bus));
#endif
#if USE_EXPANDER
    pad = attach(PAD_ADDR);
    if (pulls() != ESP_OK) {
        ESP_LOGE(TAG, "Check MCP23017 at 0x%02x", PAD_ADDR);
        return false;
    }
#else
    for (int i=0; i<11; i++) {
        if (buttons[i]<0) continue;
        ESP_ERROR_CHECK(gpio_set_direction(buttons[i], GPIO_MODE_INPUT));
        ESP_ERROR_CHECK(gpio_set_pull_mode(buttons[i], GPIO_PULLUP_ONLY));
    }
#endif
#if ENABLE_AUDIO
    audio_ready = audio_init();
    if (!audio_ready) ESP_LOGW(TAG, "Audio unavailable. Continuing silently.");
#endif
    ESP_LOGI(TAG, "PSRAM free: %u bytes", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return true;
}
