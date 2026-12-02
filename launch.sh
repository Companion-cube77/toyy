#!/bin/sh
# SplashBox launcher for NextUI / MinUI (Tools/tg5040/SplashBox.pak)
cd "$(dirname "$0")"
export LD_LIBRARY_PATH="/usr/trimui/lib:$LD_LIBRARY_PATH"
export HOME="$PWD"
./splashbox --cfg controls.cfg > log.txt 2>&1
