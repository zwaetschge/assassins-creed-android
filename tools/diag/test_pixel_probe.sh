#!/bin/sh
# Run from /w in the host-dev image after building the lazy host.
set -eu
dir=work/build-host-lazy
flags=$(grep -A5 'build .*d3d9_bridge.cpp.o:' "$dir/build.ninja" | sed -n 's/^  \(DEFINES\|INCLUDES\) = //p')
c++ -std=c++17 $flags tools/diag/pixel_probe_test.cpp "$dir/dxvk9/libac_dxvk9.a" -lvulkan -lX11 -lpthread -ldl -o /tmp/pixel-test
cd /tmp
Xvfb :87 -screen 0 1280x720x24 &
pid=$!
trap 'kill "$pid"' EXIT
sleep 1
DISPLAY=:87 DXVK_LOG_LEVEL=warn ./pixel-test
