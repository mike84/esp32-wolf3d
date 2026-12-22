# Wolf3D for ESP32-S3

A standalone [Wolf4SDL](https://github.com/CHROM3DOME/CYD_Wolf3D) port for ESP-IDF. Boot into the game menu, play with physical controls, and hear AdLib music, digitized effects and PC speaker sounds through I²S. The engine renders at 320 × 200, centred on a landscape 320 × 240 SPI display.

**Supply your own DOS data files.** The repository contains no game data, firmware images or DOS disk images. The firmware loads eight files directly from a FAT32 microSD card into PSRAM. You do not need Retro-Go, Arduino or a DOS emulator.

## Choose your hardware and edition

Use a dual-core ESP32-S3 with 8 MiB octal PSRAM and at least 4 MiB flash. The defaults target 240 MHz CPU and 80 MHz octal PSRAM. A typical module is N16R8. Check [main/pins.h](main/pins.h) before wiring.

| WOLF_BOARD | Display and SD | Controls | Sound |
| --- | --- | --- | --- |
| `freenove` | Freenove FNK0104B 2.8-inch ILI9341 and onboard one-bit SDMMC | MCP23017 expander at 0x20 | Onboard ES8311 |
| `generic` | SPI ILI9341 plus a separate SPI microSD bus | Direct GPIO switches | Standard I²S amp such as MAX98357A |

| WOLF_DATA | Data set |
| --- | --- |
| `wl1` | Wolfenstein 3D v1.4 shareware, Episode 1. Default. |
| `wl6` | Experimental full v1.4 GT / id / Activision build using GOODTIMES. Other releases can use different graphics indexes. |

The original cabinet integration ran on Freenove hardware. This standalone version has been cross-compiled for both profiles. The PC tests use WL1 data. Physical testing of these standalone images and gameplay with WL6 data are still outstanding. Spear of Destiny and earlier DOS revisions are outside the scope of these profiles.

## Prepare the microSD card

Create `roms/wolf3d` at the root of a FAT32 card. Copy the following files from an installed, extracted copy of the game. Use a matching set from **one** edition.

```text
roms/wolf3d/
    AUDIOHED.WL1
    AUDIOT.WL1
    GAMEMAPS.WL1
    MAPHEAD.WL1
    VGADICT.WL1
    VGAGRAPH.WL1
    VGAHEAD.WL1
    VSWAP.WL1
```

For the full game, all eight extensions must be `.WL6` and the firmware must be built with `-DWOLF_DATA=wl6`. Renaming files between editions will not convert them. Leave DOS configuration and save files on your PC. The port reserves names beginning with `w3-` for native files in this directory.

After cloning, check a directory or ZIP with the included Python tool. It checks the filenames, audio offsets and several file headers. It does not verify every level or extract files. The board itself requires the extracted files. Insert the card before power-up.

```sh
python check_data.py E:/roms/wolf3d
python check_data.py E:/roms/wolf3d --edition wl6
```

Run only the command for your edition, replacing E: with your card path.

## Build

Install Git and [ESP-IDF v5.3.5 for ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v5.3.5/esp32s3/get-started/index.html). Open an activated ESP-IDF terminal with Python 3.11. On Windows a short checkout path helps avoid path-length limits.

```sh
git clone https://github.com/mike84/esp32-wolf3d.git
cd esp32-wolf3d
python prepare.py
```

The first preparation downloads two pinned source trees and generates the adapted engine under `.deps/engine`. It requires no game data. The original checkouts stay unchanged. Use one of the following build commands.

**Freenove with shareware data**

```sh
idf.py -DWOLF_BOARD=freenove -DWOLF_DATA=wl1 build
```

**Other ESP32-S3 boards with shareware data**

Edit the generic assignments in [main/pins.h](main/pins.h) first.

```sh
idf.py -DWOLF_BOARD=generic -DWOLF_DATA=wl1 build
```

For the full game change `wl1` to `wl6`. CMake remembers the last selection. Pass both settings when switching. The target is set to esp32s3. Use `idf.py menuconfig` for module-specific flash size, PSRAM mode and serial console settings.

## Flash and play

**Use a dedicated board or back up its flash first.** The standalone project writes the bootloader, partition table and application. Flashing it over a multi-game cabinet can overwrite its launcher and invalidate saved data.

```sh
idf.py -p COM3 flash monitor
```

Replace COM3 with your actual port, such as `/dev/ttyACM0`. If auto-reset is unavailable, hold BOOT while tapping the board's RESET button and then release BOOT. Close other serial monitors. Ctrl+] exits the ESP-IDF monitor.

Look for the free PSRAM count and `Loaded eight .WL1 files` or the equivalent WL6 message. Select **New Game** with Start and choose a difficulty. Always-run is enabled. Quitting restarts the standalone app.

## Wiring and controls

GPIO numbers below match the shipped profiles. Verify your schematic first, including strapping pins, built-in devices and pins reserved for flash, USB or PSRAM. Use 3.3 V logic and a common ground. Check that your module provides the [SD pull-ups](https://docs.espressif.com/projects/esp-idf/en/v5.3.5/esp32s3/api-reference/peripherals/sd_pullup_requirements.html). Use an appropriate backlight driver and a speaker amplifier.

| Signal | Freenove | Generic example |
| --- | --- | --- |
| TFT SCLK, MOSI, CS | 12, 11, 10 | 12, 11, 10 |
| TFT D/C, backlight | 46, 45 | 13, 21 |
| TFT reset | Hardware reset | Hardware reset or assign LCD_RESET |
| SD CLK, CMD/MOSI, D0/MISO | 38, 40, 39 | 38, 40, 39 |
| SD chip select | Unused | 41 |
| I²C SDA, SCL | 16, 15 | Unused |
| I²S BCLK, WS, data out | 5, 7, 8 | 5, 7, 8 |
| MCLK, active-low amp enable | 4, 1 | Unused |

Use normally open switches between each input and ground. The firmware enables pull-ups. On the Freenove profile, connect the MCP23017 to the onboard 3.3 V I²C bus shared with the ES8311 at 0x18. Set the expander address pins low and hold its RESET high. A0 to B2 below refer to expander ports.

| Action | MCP23017 | Generic GPIO |
| --- | --- | --- |
| Forward / back / turn left / turn right | A3 / A1 / A4 / A5 | 1 / 2 / 16 / 17 |
| A · use or open | B0 | 4 |
| B · fire | A7 | 9 |
| Start · menu confirm or tap for next weapon | A6 | 18 |
| Menu · Escape, back or pause | A0 | 42 |
| Volume · cycle off, low, normal, high | A2 | 14 |
| L / R · strafe left / right | B1 / B2 | 15 / 47 |

Without side buttons, hold Start and move left or right to strafe. You can fire at the same time. A sideways movement cancels the weapon tap immediately. A stationary hold takes 250 ms. Volume + A also acts as a strafe modifier, and Volume + B sends Escape. For unused GPIO buttons set the corresponding entry in BUTTON_PINS to -1. Menu is a separate switch from the ESP32 hardware reset.

## Porting and troubleshooting

- **Red screen** — check the serial log for SD mount errors or a missing MCP23017. The firmware never formats a failed card.
- **Amber screen** — verify the selected data edition, extracted files and PSRAM. Check the serial error before restarting.
- **No display** — check PSRAM startup, backlight polarity, reset and SPI wiring. Adjust LCD_MADCTL for rotation or colour order and LCD_INVERT for inversion. Try LCD_HZ at 20000000 for long wires.
- **No sound** — cycle volume and verify I²S pins, amp enable and codec address. Set ENABLE_AUDIO to 0 for a silent build.
- **Different display or SD socket** — SPI2 drives the TFT and SPI3 drives the generic SD socket. A shared SPI bus, RGB panel, touch-only controls or a different codec requires changes to [main/board.c](main/board.c). Pin changes alone will not adapt these devices.

## Desktop checks

After `python prepare.py`, the optional [smoke test](tests/smoke.cpp) exercises the asset reader, IMF mixer, PCM timing, menu input, weapon taps and strafing. It expects the eight uppercase WL1 filenames in the test process's working directory. With a C and C++17 compiler on Linux or macOS, build in the project root, then run from your extracted data folder.

```sh
mkdir -p build
cc -c .deps/engine/fmopl.c -o build/fmopl.o
c++ -std=c++17 -Imain -I.deps/engine tests/smoke.cpp build/fmopl.o -lm -o build/smoke
test_binary="$PWD/build/smoke"
(cd /path/to/roms/wolf3d && "$test_binary")
```

See [NOTICE.md](NOTICE.md) for source revisions, changes and credits, and [LICENSE](LICENSE) for the adapter licence.
