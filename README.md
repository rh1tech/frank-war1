<a href="https://frank2350.com/"><img src="https://raw.githubusercontent.com/rh1tech/frank/master/.github/frank-banner.svg" alt="FRANK: small boards that run old computers and consoles. frank2350.com, rh1.tech, by Mikhail Matveev" width="100%"></a>

<p align="center"><a href="https://frank2350.com/"><b>frank2350.com</b></a> · <a href="https://frank2350.com/firmware">All firmware</a> · <a href="https://rh1.tech/">rh1.tech</a></p>

# FRANK Warcraft

Warcraft: Orcs & Humans for the Raspberry Pi Pico 2 (RP2350), with HDMI, VGA or composite output, SD card, USB or PS/2 keyboard and mouse, gamepads and AdLib music.

The engine is [war1](https://github.com/acoto87/war1), an open-source reimplementation in C. The port adds the platform for the boards and a computer opponent that behaves like the original game's (WAR.EXE "FLOPPY VERSION 1.20"): same decisions, same order of work, same random draws. [docs/ai.md](docs/ai.md) describes it in detail.

The game's files are not in this repository. The computer player was worked out from a decompilation of the game, and some of its small number tables have the original's values (see *Credits*). You need your own copy of the game's `DATA.WAR`.

## Screenshots

| Welcome screen | Title | Orcs, mission 3 |
|:---:|:---:|:---:|
| ![Welcome screen](screenshots/welcome.png) | ![Title](screenshots/title.png) | ![Orcs, mission 3](screenshots/orcs.png) |
| **Humans, mission 12** | **Paused game** | **Settings** |
| ![Humans, mission 12](screenshots/game.png) | ![Paused game](screenshots/paused.png) | ![Settings](screenshots/settings.png) |

## Supported Boards

The firmware is built on [frank-sdk](https://github.com/rh1tech/frank-sdk), and runs on every board it supports that has a picture output:

| ID | Board | Video | Sound | Keyboard / mouse / pad |
|----|-------|-------|-------|------------------------|
| M1 | Murmulator 1.x pinout (FRANK M1, M1P2) | HDMI (PIO), VGA (PIO) | I2S DAC, PWM, HDMI | USB, PS/2 |
| M2 | [FRANK](https://rh1.tech/projects/frank?area=about) M2 / [Murmulator](https://murmulator.ru) 2.0 pinout | HDMI, VGA (HSTX or PIO), composite | I2S DAC, PWM, HDMI | USB, PS/2, NES/SNES |
| NA | FRANK Next rev A (1.xx) | HDMI | TLV320 codec, HDMI | USB (on-board hub) |
| NB | FRANK Next rev B (2.xx), not tested | HDMI | TLV320 codec, HDMI | USB (on-board hub) |
| FZ | FRANK Z0 | HDMI | TLV320 codec (speaker or jack), PCM5122 HAT, HDMI | USB (PIO-USB) |
| FN | FRANK Nano | HDMI | HDMI | USB (PIO-USB) |
| Z0 | [Waveshare RP2350-PiZero](https://www.waveshare.com/rp2350-pizero.htm) | HDMI (PIO) | I2S DAC module, PCM5122 HAT, PWM, HDMI | USB (PIO-USB socket), PS/2, NES/SNES |
| OP | [Olimex PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/PICO-PC/) with a Pico 2 | HDMI, VGA (HSTX or PIO) | PWM, HDMI | USB, PS/2, NES/SNES |
| AF | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) | HDMI | TLV320 codec, HDMI | USB (PIO-USB) |
| OL | [Olimex RP2350pc](https://www.olimex.com/Products/RaspberryPi/PICO/RP2350pc/) | HDMI | ES8311 codec, HDMI | USB (on-board hub) |
| C2 | FRANK Core 2 / Core 2U (the master chip) | HDMI | I2S DAC, HDMI | USB (on-board hub) |
| PB | FRANK PGA rev B (2.00): a PGA2350 on the M2 pinout | HDMI, VGA (HSTX or PIO), one-pin composite (NTSC) | I2S DAC | USB, PS/2 |

The pins of each board are in frank-sdk's board pages: [docs/boards](https://github.com/rh1tech/frank-sdk/tree/main/docs/boards).

## Features

- 60 frames a second, also in the last missions, at 504 MHz (measured on the M2 with HDMI)
- Both campaigns, with the original's computer opponent
- OPL2 music played live, digitized sounds and speech
- Sound through HDMI, an I2S DAC, PWM, the board's codec or a PCM5122 DAC HAT, switchable while the game runs
- Any mission of either side can be started from the menu
- USB and PS/2 mouse and keyboard; USB gamepads (XInput, DualShock 4, DualSense, generic HID), NES and SNES pads move the pointer
- 320x200 in the middle of a 640x480 signal, or stretched over the full height as a VGA monitor showed it
- CRT effect (scanlines or an aperture grille) on the HSTX HDMI boards
- A clock that fails to start goes back to the safe ones by itself

Not there: saving and loading. The engine has neither yet, so the game's own Save and Load buttons do nothing; the menu's "Start a mission" is the way back to where you were.

## Hardware Requirements

- One of the boards above, or a Raspberry Pi Pico 2 (RP2350) wired as one of them
- **8MB QSPI PSRAM** (mandatory)
- **SD card**
- **Mouse** (USB or PS/2), or a gamepad; a keyboard for the hot keys

### PSRAM Options

FRANK Warcraft requires 8MB PSRAM to run. You can obtain PSRAM-equipped hardware in several ways:

1. **Solder a PSRAM chip** on top of the Flash chip on a Pico 2 clone (SOP-8 flash chips are only available on clones, not the original Pico 2)
2. **Build a [Nyx 2](https://rh1.tech/projects/nyx?area=nyx2)** -- a DIY RP2350 board with integrated PSRAM
3. **Purchase a [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107)** -- a ready-made Pico 2 with 8MB PSRAM
4. **Use a board with PSRAM on it**: FRANK Next, Z0 and Nano, Waveshare RP2350-PiZero, Fruit Jam, Olimex RP2350pc, FRANK Core 2

On M1 and M2 the PSRAM chip-select pin is found from the chip package: GPIO47 on an RP2350B, GPIO19 (M1) or GPIO8 (M2) on an RP2350A.

## Firmware Files

`<board>_frank-war1_<version>.uf2` is the board's default output (HDMI), `<board>_frank-war1-<output>_<version>.uf2` another one: `vga` (HSTX: M2, PB, OP), `vgapio` (PIO: M1, M2, PB, OP), `composite` (M2), `cvbs` (one pin: PB).

The HDMI image is plain DVI until Settings > Sound > Output is HDMI. Del held at power-on goes back to DVI and the default clocks.

### Clocks

504 / 126 / 126 MHz (CPU / PSRAM / flash) by default; 378 MHz can be chosen in Settings > System. HDMI through PIO (M1, Z0) and composite are 504 only (`cvbs`: 501). The image starts at the safe clocks (378 / 66 / 66, or 504 / 66 / 66 where 378 has no picture) and comes back to them when a start hangs.

## SD Card Setup

1. Format an SD card as FAT32 or exFAT
2. Copy `DATA.WAR` of Warcraft: Orcs & Humans for DOS (retail or the shareware demo) to `/war1/DATA.WAR`

From version 1.xx: the same folder works. The settings are now in `/frank-war1.ini`; `/war1/frank.cfg` and `/war1/launch.cfg` are not read any more.

| Key | Values | Meaning |
|-----|--------|---------|
| `cpu_mhz` | 378, 504 (default) | CPU clock |
| `psram_mhz`, `flash_mhz` | 66, 84, 100, 126 (default), 168 | Memory clocks at most (the board's top) |
| `shift_x`, `shift_y` | -32..32 | Picture shift |
| `stretch` | 0, 1 | The picture over the full height |
| `show_fps` | 0, 1 | Frames a second in the corner |
| `crt`, `crt_strength` | `off`, `scanlines`, `grille`; 0..10 | The CRT effect |
| `tv` | `ntsc`, `pal` | Composite TV system |
| `audio` | `auto`, `hdmi`, `speaker`, `headphones`, `hat` | Sound output |
| `fx_volume`, `music_volume` | 0..10 | Volumes |
| `mouse`, `left_handed` | 1..10; 0, 1 | Pointer speed; the mouse buttons swapped |
| `keyboard` | 0 US, 1 UK, 2 German, 3 French | Keyboard layout |
| `pad_speed`, `dead_zone` | 1..10; 5..60 | The pad's pointer speed and its stick's dead zone |
| `intro`, `welcome` | 0, 1 | The game's introduction; the welcome screen |

All of them are in F12 too.

## Controls

| Input | Action |
|-------|--------|
| Left button | Select, choose; drag for a group |
| Right button | Move or attack with what is selected |
| Arrow keys, or the pointer at the edge | Scroll the map |
| **F12** (pad: Back / Select) | Menu over the game, Settings |

The rest is the original's: see the game's manual.

## Building

Needs the [Pico SDK](https://github.com/raspberrypi/pico-sdk) (2.0+, `PICO_SDK_PATH`) and the ARM GCC toolchain.

```bash
git clone --recursive https://github.com/rh1tech/frank-war1.git
cd frank-war1
./build.sh M2                              # HDMI, into build/fw
./build.sh M2 -DFRANK_VIDEO_OUT=vga        # another output
./release.sh 2.00                          # every board and output, into release/
```

| Option | Description |
|--------|-------------|
| `-DFRANK_BOARD=M2` | M1 M2 NA NB FZ FN Z0 OP AF OL PB C2 |
| `-DFRANK_VIDEO_OUT=hdmi` | `hdmi`, `vga`, `composite` or `cvbs`, where the board has it |
| `-DFRANK_VGA_BACKEND=hstx` | VGA through `hstx` or `pio` |
| `-DFRANK_CONSOLE=usb` | Development: the native USB is a serial console (`~BOOT~` reboots into BOOTSEL) |

Flashing: hold BOOTSEL while powering up, then copy the UF2 to the `RP2350` drive or `picotool load -v -x FILE.uf2`.

| Path | What it is |
|---|---|
| `src/` | The firmware: start, picture, sound, settings, menus (`src/ui/`), the game's platform layer (`src/game/`) |
| `port/` | Glue between war1 and the platform: a small SDL3 stand-in (`fsdl.c`), the original computer player, unit scripts, orders and movement |
| `host/` | The same game on macOS/Linux with SDL3 |
| `third_party/` | war1, emu8950, Apogee AL_MIDI (see Credits) |
| `tools/host_render.sh` | Draws the menus on the desktop, to PNGs |
| `tools/psram_unstick/` | RAM-only loader that frees a board whose flash reads back as noise in BOOTSEL |
| `tools/agent/` | The kit that played both campaigns on the host build, and the 24 winning replays |

### On the desktop

    host/build.sh         # clang, SDL3 via pkg-config -> build/host/war1-host

Link or copy `DATA.WAR` into `build/host/run/` and run the binary from there:

    cd build/host/run && WAR_WINDOW=1 ../war1-host           # windowed play
    ../war1-host --race human --mission 3                    # straight into a campaign mission

Without `WAR_WINDOW` it is headless and deterministic: virtual time only advances while the game waits for its next frame. `host/plat_host.c` lists its options (input scripts, recording, replay checks, WAV capture).

## Campaign replays

`tools/agent/replays/` holds a winning playthrough of every campaign mission,
human 1-12 and orc 1-12, as frame-stamped host scripts. Each replay
reproduces only on the build it was made with; `replays/README.txt` names it,
and `tools/agent/README.md` explains how to rebuild it and play a replay:

    cd build/host/run
    WAR_AILOG=/dev/null WAR_FIXED=1 WAR_SCRIPT=../../../tools/agent/replays/orc12-win.txt \
        ../war1-host-agent39 --race orc --mission 12

A replay ends with `campaign result: win at tick T`.

On this build the orc replays win with the fog edge fix off (`WAR_FOGFIX=0`;
it is on by default); the human ones were made on earlier builds and drift.

A whole campaign can be played from the menus, each mission by its replay:
`WAR_CAMPAIGN=DIR` on the host, the console's `campaign` on the board (a
`-DFRANK_CONSOLE=usb` build), with `DIR/L<level>.txt` (`/war1/L<level>.txt` on the card) per
level: the replay with its `quit` line dropped, level 117 + 2 x (mission - 1)
for humans, 118 + 2 x (mission - 1) for orcs. The board's `speed <n>` plays
up to n times faster (as fast as it can).

## Credits

- **Warcraft: Orcs & Humans** © 1994 Blizzard Entertainment. Not included;
  bring your own data.
- **[war1](https://github.com/acoto87/war1)** by Alejandro Coto Gutiérrez:
  the engine (zlib license), with its bundled libraries in
  `third_party/war1/deps` (shl, TinySoundFont, stb).
- **[emu8950](https://github.com/digital-sound-antiques/emu8950)** by Mitsutaka
  Okazaki, with Graham Sanderson's RP2040 optimisations: the OPL2 emulator
  for the music (MIT).
- **Apogee Sound System AL_MIDI** © 1994-1995 Apogee Software, Ltd., as
  released under the GPL and used in Chocolate Blood: the Adlib MIDI player and
  General MIDI timbre bank (GPL-2.0-or-later).
- **[frank-sdk](https://github.com/rh1tech/frank-sdk)** (MIT): board support,
  video, audio, input and storage, with their own credits.
- **[Inter](https://rsms.me/inter/)** by Rasmus Andersson: the menus' font
  (OFL, `fonts/OFL.txt`).
- **[Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)** and
  **[TinyUSB](https://github.com/hathach/tinyusb)** (BSD-3-Clause, MIT).
- **[SDL3](https://www.libsdl.org/)** for the host build (zlib).

The original computer player was worked out from a decompilation of WAR.EXE
1.20 made with **warcraft1-rebirth**'s tools, and checked against the community's
**[Insider's Guide](https://www.blizzardarchive.com/pub/Misc/INSIDE.PDF)** and
**[war1gus](https://github.com/Wargus/war1gus)**'s campaign scripts.
`docs/ai.md` describes the behaviour in our own words, and the code is our own;
some small tables in `port/` (target priorities, attack ranges and the like)
have the original's values.

The campaign strategies behind the replays drew on the mission walkthroughs at
[warcraftone.blogspot.com](https://warcraftone.blogspot.com/),
[StrategyWiki](https://strategywiki.org/wiki/Warcraft:_Orcs_%26_Humans) and
[GameFAQs](https://gamefaqs.gamespot.com/pc/565021-warcraft-orcs-and-humans/faqs).

## License

GPL-2.0-or-later. See [LICENSE](LICENSE). Third-party code keeps its own license, as noted in each file and above.

## Author

Mikhail Matveev <xtreme@rh1.tech>
