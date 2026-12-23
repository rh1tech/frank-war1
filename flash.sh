#!/bin/bash
# flash.sh: load build/fw's image (build.sh) with picotool, the board in BOOTSEL
picotool load build/fw/*_war1_*.uf2 -f && picotool reboot
