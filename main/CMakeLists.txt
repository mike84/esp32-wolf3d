set(engine "${CMAKE_CURRENT_LIST_DIR}/../.deps/engine")
if(NOT EXISTS "${engine}/wolf.lf")
    message(FATAL_ERROR "Run python prepare.py from the repository root before building")
endif()
idf_component_register(SRC_DIRS "." "${engine}" INCLUDE_DIRS "." "${engine}"
    LDFRAGMENTS "${engine}/wolf.lf"
    REQUIRES driver fatfs sdmmc esp_timer esp_psram)
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    VERSIONALREADYCHOSEN CARMACIZED GOODTIMES WOLF3D_CYD_PORT
    CYD_WOLF_BASIC_SOUND=1 CYD_WOLF_DRAW_STATUSBAR_ART=1 CYD_WOLF_DRAW_SPRITES=1
    CYD_WOLF_DRAW_WEAPON=1 CYD_WOLF_WALL_COLUMN_STEP=1 CYD_WOLF_WALL_TEXTURE_CACHE=1
    CYD_WOLF_WALL_TEXTURE_CACHE_SLOTS=64 CYD_WOLF_WALL_TEXTURE_DIM=64 CYD_S2_FACE_ENABLE=0
    SDL_GetTicks=wolf_ticks SDL_Delay=wolf_delay)
if(WOLF_DATA STREQUAL "wl1")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE UPLOAD)
endif()
if(WOLF_BOARD STREQUAL "generic")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WOLF_GENERIC=1)
endif()
file(GLOB adapted "${engine}/*.cpp")
set_source_files_properties(${adapted} PROPERTIES COMPILE_FLAGS "-Os -w -fno-exceptions -fno-rtti -fno-strict-aliasing -fwrapv")
set_source_files_properties("${engine}/fmopl.c" PROPERTIES COMPILE_FLAGS "-O2 -fsingle-precision-constant -Wno-error")
