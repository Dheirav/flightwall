#!/bin/bash
# Builds dist/FlightWall.exe from WSL with Zig: no Windows toolchain, no admin.
#   node tools/gen-data.js && node tools/gen-icon.js   (only when the data or icon change)
#   ./build.sh
set -e
cd "$(dirname "$0")/native"; mkdir -p ../dist
Z=${ZIG:-$HOME/.local/opt/zig-x86_64-linux-0.14.1/zig}
$Z cc -target x86_64-windows-gnu -O2 -Wall -o ../dist/FlightWall.exe \
  main.c config.c adsb.c render.c wizard.c names.c update.c route.c spotter.c selftest.c worlddata.c flightwall.rc \
  -lgdi32 -luser32 -lwinhttp -lshell32 -lole32 -luuid -lcomctl32 -ladvapi32 -ldwmapi -lwtsapi32 -Wl,--subsystem,windows
ls -la ../dist/FlightWall.exe
