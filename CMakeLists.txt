# frank-war1: Warcraft: Orcs & Humans (war1) on frank-sdk. See build.sh, release.sh.
cmake_minimum_required(VERSION 3.19)

# The board: every frank-sdk board with a picture (frank-sdk/boards/*.yaml)
set(WAR_BOARDS M1 M2 NA NB FZ FN Z0 OP TW AF OL PB C2)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${WAR_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(NOT FRANK_BOARD IN_LIST WAR_BOARDS)
    message(FATAL_ERROR "frank-war1: FRANK_BOARD must be one of ${WAR_BOARDS}")
endif()

# frank-sdk: the submodule, or a checkout next to it while both change
set(FRANK_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/frank-sdk" CACHE PATH "frank-sdk checkout")

# The USB ports. Where the native port is the only USB host it is the
# keyboard's, mouse's and pads': no console on M1/M2/OP/PB (their UART0 pins
# are a PS/2 port), the UART on NA/NB/TW/OL. A bench build takes
# -DFRANK_CONSOLE=usb (the native port is then the console, PS/2 the
# keyboard). Z0, FN, FZ, AF keep the SDK's choice: the console on the native
# port, the host on PIO-USB.
if(NOT DEFINED FRANK_CONSOLE)
    if(FRANK_BOARD MATCHES "^(M1|M2|OP|PB)$")
        set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
    elseif(FRANK_BOARD MATCHES "^(NA|NB|TW|OL)$")
        set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
    endif()
endif()
if(NOT DEFINED FRANK_USB_HOST AND FRANK_BOARD MATCHES "^(M1|M2|OP|PB|NA|NB|TW|OL)$")
    if(FRANK_CONSOLE STREQUAL "usb")
        set(FRANK_USB_HOST none CACHE STRING "USB host: native, pio or none")
    else()
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()

include(${FRANK_SDK_PATH}/cmake/board.cmake)

# The picture: HDMI everywhere, VGA on M1, M2, OP and PB, composite on M2,
# the one-pin composite (cvbs) on PB
set(FRANK_VIDEO_OUT "hdmi" CACHE STRING "Video output: hdmi, vga, composite or cvbs")
if(FRANK_VIDEO_OUT STREQUAL "vga" AND NOT FRANK_BOARD MATCHES "^(M1|M2|OP|PB)$")
    message(FATAL_ERROR "frank-war1: VGA is on M1, M2, OP and PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "cvbs" AND NOT FRANK_BOARD STREQUAL "PB")
    message(FATAL_ERROR "frank-war1: the one-pin composite (cvbs) is on PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "composite" AND NOT FRANK_BOARD STREQUAL "M2")
    message(FATAL_ERROR "frank-war1: composite is on M2")
endif()
if(FRANK_HDMI_BACKEND STREQUAL "murm")
    message(FATAL_ERROR "frank-war1: no murm images: its DVI has no 640x480 for the menus (the HDMI image is DVI unless the sound is on HDMI)")
endif()

# The clocks: 378 MHz at least, 504 by default. The image starts at the safe
# ones, 504 / 66 / 66 MHz (CPU / PSRAM / flash; not 378: many TVs take no HDMI from it); the settings' (504 / 126 /
# 126) are put to work at the start (src/fw_cfg.c). PIO HDMI wants a
# multiple of 252: 504 only. Composite is 504 only (frank-sdk
# docs/gotchas/composite-504-only.md), the one-pin composite 501.
set(WAR_CPU_FIXED 0)
if(FRANK_VIDEO_OUT STREQUAL "composite")
    set(CPU_SPEED 504)
    set(WAR_CPU_FIXED 1)
elseif(FRANK_VIDEO_OUT STREQUAL "cvbs")
    set(CPU_SPEED 501)
    set(FRANK_CPU_MHZ 501)   # frank-sdk's, which takes 315 unless told
    set(WAR_CPU_FIXED 1)
elseif(FRANK_VIDEO_OUT STREQUAL "hdmi" AND (FRANK_HDMI_BACKEND STREQUAL "pio" OR FRANK_BOARD MATCHES "^(M1|Z0)$"))
    set(CPU_SPEED 504)
    set(WAR_CPU_FIXED 1)
else()
    set(CPU_SPEED 504)
endif()
if(CPU_SPEED GREATER_EQUAL 500)
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_65")
else()
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_50")
endif()
message(STATUS "frank-war1: ${FRANK_BOARD}, ${FRANK_VIDEO_OUT}, ${CPU_SPEED} MHz")

# -DWAR_BENCH=1: the settings' bench commands (rm)
set(WAR_BENCH 0 CACHE STRING "Speed lines on the console")

# version.txt: "2 0" is 2.00
file(READ "${CMAKE_CURRENT_LIST_DIR}/version.txt" _v)
string(REGEX MATCHALL "[0-9]+" _v "${_v}")
list(GET _v 0 _major)
list(GET _v 1 _minor)
math(EXPR _minor "${_minor}")
if(_minor LESS 10)
    set(_minor "0${_minor}")
endif()
set(FRANK_VERSION "${_major}.${_minor}")

include(${FRANK_SDK_PATH}/pico_sdk_import.cmake)
project(frank-war1 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()
add_subdirectory(${FRANK_SDK_PATH} frank-sdk)

# ---- the engine: war1 (one translation unit, war1.c) on the port layer (the
# SDL3 subset it uses, port/fsdl.c) ----
set(W1 third_party/war1)
# its memory, all of it in the PSRAM heap: war1's own zones, made once
set(WAR_PERM_SIZE  "6815744" CACHE STRING "war1 global zone, bytes")   # 6.5 MB
set(WAR_FRAME_SIZE "262144"  CACHE STRING "war1 per-frame zone, bytes")
set(WAR_AUDIO_SIZE "393216"  CACHE STRING "war1 music (MIDI) zone, bytes")
add_library(war_engine OBJECT ${W1}/src/war1.c port/fsdl.c)
target_include_directories(war_engine PRIVATE port/include port ${W1}/src ${W1}/deps/include src src/game)
target_compile_definitions(war_engine PRIVATE
    WAR_FRANK=1 FRANK_BOARD=1 NDEBUG_WAR=1
    WAR_PERM_SIZE=${WAR_PERM_SIZE} WAR_FRAME_SIZE=${WAR_FRAME_SIZE} WAR_AUDIO_SIZE=${WAR_AUDIO_SIZE}
    FSDL_LOG_MIN=SDL_LOG_PRIORITY_WARN)
# war1 was written where int32_t is int and enums are int-sized (it asserts
# its structs' layouts): arm-none-eabi has long and short enums.
# -ffp-contract=off: no fused multiply-adds, so the floats match the host
# build's bit for bit (recorded games replay, port/wdet_math.h).
set(WAR_ENGINE_OPT "-O2" CACHE STRING "The engine's optimisation")
target_compile_options(war_engine PRIVATE ${WAR_ENGINE_OPT} -ffunction-sections -fdata-sections -fno-strict-aliasing -std=gnu11 -fno-short-enums -ffp-contract=off
    -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
    -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
    -include ${CMAKE_CURRENT_LIST_DIR}/src/fw_heap.h
    -Wno-unused -Wno-sign-compare -Wno-implicit-fallthrough -Wno-missing-field-initializers
    -Wno-override-init -Wno-pointer-sign -Wno-char-subscripts -Wno-format)
target_link_libraries(war_engine PRIVATE pico_stdlib_headers)

# the music: Apogee's AL_MIDI and its GM timbres (GPL-2.0-or-later, from
# Chocolate Blood) on emu8950 (MIT), played on core 1
set(OPL_SOURCES third_party/apogee_opl/al_midi.c third_party/apogee_opl/ll_man.c third_party/apogee_opl/gmtimbre.c
    third_party/emu8950/emu8950.c src/game/opl_war.c)
set_source_files_properties(${OPL_SOURCES} PROPERTIES COMPILE_OPTIONS "-O2;-Wno-unused;-Wno-sign-compare")

add_executable(frank-war1
    src/main.c src/fw_bench.c src/fw_cfg.c src/fw_heap.c src/fw_hot.c src/fw_sound.c src/fw_ui.c src/fw_video.c src/ui_hal_pico.c src/font6x8.c
    src/game/plat_frank.c src/game/sys_fatfs.c ${OPL_SOURCES}
    src/ui/fonts.c src/ui/gfx.c src/ui/ingame.c src/ui/page.c src/ui/palette.c src/ui/settings_ui.c src/ui/theme.c
    src/ui/ui_core.c src/ui/warlogo.c src/ui/welcome.c
    $<TARGET_OBJECTS:war_engine>)
target_include_directories(frank-war1 PRIVATE src src/game src/ui src/ui/fonts port third_party/apogee_opl third_party/emu8950)
target_compile_options(frank-war1 PRIVATE -O3)

# AF has no SRAM for the CRT look's tables
set(WAR_CRT 1)
if(FRANK_BOARD STREQUAL "AF")
    set(WAR_CRT 0)
endif()
target_compile_definitions(frank-war1 PRIVATE
    USE_EMU8950_OPL=1 EMU8950_NO_TIMER=1 EMU8950_NO_RATECONV=1 EMU8950_SLOT_RENDER=0
    FRANK_VERSION="${FRANK_VERSION}"
    PICO_MALLOC_PANIC=0
    PICO_CORE1_STACK_SIZE=0
    FRANK_CPU_MHZ=${CPU_SPEED}
    FRANK_VREG=${CPU_VOLTAGE}
    FRANK_PSRAM_MHZ=66
    FRANK_FLASH_MHZ=66
    FW_CPU_FIXED=${WAR_CPU_FIXED}
    WAR_BENCH=${WAR_BENCH}
    FRANK_AUDIO_RING=2048
    FRANK_HDMI_AUDIO_RING=2048
    FRANK_CORE1_STACK=4096      # the picture's interrupt and the sound
    FRANK_VIDEO_CRT=${WAR_CRT}
    FRANK_CONSOLE_LINE=128)
target_link_libraries(frank-war1
    pico_stdlib pico_multicore pico_sync hardware_clocks hardware_dma hardware_pio hardware_irq hardware_interp
    hardware_exception hardware_flash frank_video frank_audio frank_storage frank_input)

set(WAR_OUT_NAME ${FRANK_VIDEO_OUT})
if(FRANK_VIDEO_OUT STREQUAL "vga" AND FRANK_VGA_BACKEND STREQUAL "pio")
    set(WAR_OUT_NAME vgapio)
endif()
frank_firmware(frank-war1 NAME war1_${WAR_OUT_NAME})
frank_linker_script(frank-war1 STACK_KB 32)

# the engine's .data and .bss go to PSRAM (313 KB), in frank-sdk's linker script
set(_ld_file ${CMAKE_CURRENT_BINARY_DIR}/frank-war1_memmap_frank.ld)
file(READ ${_ld_file} _ld)
set(_data_in "        __psram_data_start__ = .;
")
set(_bss_in "        __psram_bss_start__ = .;
")
string(FIND "${_ld}" "${_data_in}" _a)
string(FIND "${_ld}" "${_bss_in}" _b)
if(_a LESS 0 OR _b LESS 0)
    message(FATAL_ERROR "frank-war1: frank-sdk's linker script no longer has the PSRAM sections this patches")
endif()
string(REPLACE "${_data_in}" "${_data_in}        *war_engine.dir*(.data .data.*)
" _ld "${_ld}")
string(REPLACE "${_bss_in}" "${_bss_in}        *war_engine.dir*(.bss .bss.* COMMON)
" _ld "${_ld}")

# ... and its hot functions to SRAM (src/war_hot.ld), in a section before
# .text, whose *(.text*) would take them. Their flash copy sits at a fixed
# offset past the end of the image; src/fw_hot.c copies it at the start.
set(WAR_HOT_FLASH 0x180000)
file(READ src/war_hot.ld _hot)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/war_hot.ld)
set(_text_in "    .text : {
        __logical_binary_start = .;")
string(FIND "${_ld}" "${_text_in}" _at)
if(_at LESS 0)
    message(FATAL_ERROR "frank-war1: the linker script's .text is not where it was")
endif()
string(REPLACE "INCLUDE \"frank_ram_first.ld\"" "" _ld "${_ld}")
string(REPLACE "${_text_in}" "    INCLUDE \"frank_ram_first.ld\"
    .ram_hot : AT(ORIGIN(FLASH) + ${WAR_HOT_FLASH}) {
        . = ALIGN(4);
        __ram_hot_start__ = .;
${_hot}
        . = ALIGN(4);
        __ram_hot_end__ = .;
    } > RAM
    __ram_hot_source__ = LOADADDR(.ram_hot);

${_text_in}" _ld "${_ld}")
string(REPLACE "    .ram_vector_table (NOLOAD): {
" "    .ram_vector_table (NOLOAD): {
        . = ALIGN(512);
" _ld "${_ld}")
file(WRITE ${_ld_file} "${_ld}")
target_link_options(frank-war1 PRIVATE -Wl,-Map=frank-war1.map -Wl,--gc-sections -Wl,--no-enum-size-warning)
