"""Fetch pinned engine sources and stage the ESP-IDF port under .deps."""
# SPDX-License-Identifier: GPL-2.0-only
from pathlib import Path
import re
import subprocess

deps = Path(__file__).resolve().parent / ".deps"
out = deps / "engine"
out.mkdir(parents=True, exist_ok=True)


def fetch(name, url, commit):
    path = deps / name
    def git(*args):
        return subprocess.check_output(["git", "-C", path, *args]).strip()
    if not path.exists():
        subprocess.run(["git", "init", "-q", path], check=True)
        git("remote", "add", "origin", url)
    if not (path / ".git").is_dir() or git("remote", "get-url", "origin").decode() != url:
        raise SystemExit(f"Unexpected checkout: {path}")
    if subprocess.run(["git", "-C", path, "rev-parse", "-q", "--verify", "HEAD"],
                      stdout=subprocess.DEVNULL).returncode:
        git("fetch", "--depth=1", "--no-tags", "origin", commit)
        git("checkout", "--detach", commit)
    if git("rev-parse", "HEAD").decode() != commit or git("status", "--porcelain"):
        raise SystemExit(f"Expected clean {name} at {commit}")
    return path


src = fetch("wolf", "https://github.com/CHROM3DOME/CYD_Wolf3D.git",
            "33f747e94def8781bb0f879b188d600f3e448cc0")
fm = fetch("tiny386", "https://github.com/hchunhui/tiny386.git",
           "178c84e1c67ed672100b27714f2e4e45577e56f7")
lib = src / "lib/Wolf4SDL/src"

def read(p):return p.read_text(encoding="utf8")
def save(p,s):
    s=s.replace('<SDL.h>','"SDL.h"').replace('../../../include/board_config.h','board_config.h')
    if not p.exists() or read(p)!=s:p.write_text(s,encoding="utf8")
for p in lib.glob("*"):
    if p.suffix not in (".cpp",".h",".inc") or p.name in ("signon.cpp","id_sd.cpp"):continue
    s=read(p).replace("    SignonScreen ();","    VL_SetVGAPlaneMode (); // Allocate the renderer without the desktop splash.")
    if p.name=="wl_main.cpp":
        init="    always_run = false;\n    crosshair = false;"
        assert init in s
        s=s.replace(init,init.replace("always_run = false","always_run = true"),1)
    if p.name=="wl_agent.cpp":
        # Consume taps when the engine can switch weapons, including after an attack.
        check="    if(buttonstate[bt_nextweapon] && !buttonheld[bt_nextweapon])"
        assert check in s
        s=s.replace("    int newWeapon = -1;", """    extern bool wolf_take_weapon_tap();
    const bool tapped = wolf_take_weapon_tap();
    int newWeapon = -1;""",1)
        s=s.replace(check,"    if(tapped || (buttonstate[bt_nextweapon] && !buttonheld[bt_nextweapon]))")
    save(out/p.name,s)
for name in ("sound_stub.cpp","sdl_cyd.cpp","perf_cyd.cpp","resource_trace.cpp","resource_trace.h"):
    s=read(src/"src/wolf3d"/name).replace("#include <Arduino.h>",'#include "clock.h"')
    if name=="sdl_cyd.cpp":
        s=s[:s.index("void pumpSerialEvents()")]+"""void pumpSerialEvents(){}
}
extern "C" void furi_log_print_format(int,const char*,const char*,...){}
"""+s[s.index('extern "C" int SDL_Init'):]
        s=re.sub(r"(?m)^\s*Serial.printf.*$","",s)
    save(out/name,s)
save(out/"board_config.h","#pragma once\n")
save(out/"clock.h",'''#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
static inline uint32_t micros(){return esp_timer_get_time();}
static inline uint32_t millis(){return esp_timer_get_time()/1000;}
static inline void delay(unsigned ms){vTaskDelay(pdMS_TO_TICKS(ms)?:1);}
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
''')
# The default malloc path places large tables in PSRAM. Leave headroom for PCM.
fm_src = read(fm/"fmopl.c")
needle = "Limit( outd[0] , OPL_MAXOUT, OPL_MINOUT )"
if needle not in fm_src:
    raise SystemExit("Unexpected FM core")
save(out/"fmopl.c", fm_src.replace(needle, needle.replace("outd[0]", "outd[0] / 2")))
save(out/"fmopl.h", read(fm/"fmopl.h"))
names=sorted(p.stem for p in out.glob("*.cpp"))
save(out/"wolf.lf","[scheme:wolf_ram]\nentries:\n    bss -> extern_ram\n\n[mapping:wolf_ram]\narchive: libmain.a\nentries:\n"+"".join(f"    {n} (wolf_ram)\n" for n in names))
print("Wolf4SDL and FMOPL ready")
