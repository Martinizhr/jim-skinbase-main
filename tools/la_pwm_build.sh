#!/usr/bin/env bash
# Build tools/la_pwm against the libsigrok in ~/sr. Result: ~/sr/bin/la_pwm
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SR="${SR_PREFIX:-$HOME/sr}"
gcc -O2 -Wall -o "$SR/bin/la_pwm" "$HERE/la_pwm.c" -I"$SR/include" $(pkg-config --cflags glib-2.0) \
    -L"$SR/lib" -Wl,-rpath,"$SR/lib" -lsigrok $(pkg-config --libs glib-2.0)
echo "built $SR/bin/la_pwm"
