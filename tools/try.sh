#!/bin/sh
# Builds the test version and, only if that worked, plays a script in the emulator: sh tools/try.sh "wait 60;shot a;quit" [out] [timeout]
cd "$(dirname "$0")/.." || exit 1
rm -f build/make.log; mkdir -p build
/c/devkitPro/msys2/usr/bin/bash.exe -lc "cd '$(pwd)' && make dev=1" > build/make.log 2>&1 || { grep -E 'rror|undefined' -A4 build/make.log | head -50; echo "BUILD FAILED"; exit 1; }
grep -E 'warning' -A4 build/make.log | head -30
[ -n "$1" ] || exit 0
pwsh -NoProfile -File tools/shots.ps1 -Script "$(printf '%s' "$1" | tr ';' '\n')" -Out "${2:-build/shots}" -Timeout "${3:-40}"
