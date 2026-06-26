#!/usr/bin/env bash
#
# temp_watch.sh — live LM75BD temperature read over the J-Link.
#
# Polls the on-chip global `g_lm75_temp_c10` (int16, units of 0.1 C) that the
# firmware updates ~2x/second, decodes it and prints it once per interval.
# No UART/serial needed; uses the SWD debug probe that's already connected.
#
# Usage:   tools/temp_watch.sh [interval_seconds]   (default 1)
# Stop:    Ctrl-C
#
# Notes:
# - The variable address is re-derived from firmware.elf on every launch, so it
#   stays correct across rebuilds.
# - Each sample opens its own J-Link session (~0.5 s), so the probe is busy while
#   this runs — you can't flash at the same time.

set -u

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF="$REPO/.pio/build/custom_ra6t1/firmware.elf"
NM="$HOME/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm"
DEVICE="R7FA6T1AD"
SPEED=1000
INTERVAL="${1:-1}"
SYM="g_lm75_temp_c10"

command -v JLinkExe >/dev/null 2>&1 || { echo "error: JLinkExe not found on PATH" >&2; exit 1; }
[ -f "$ELF" ] || { echo "error: $ELF not found — build first (pio run)" >&2; exit 1; }
[ -x "$NM" ] || NM="arm-none-eabi-nm"

# Resolve the symbol address from the ELF (hex, e.g. 1ffe00b0).
ADDR="$($NM "$ELF" 2>/dev/null | awk -v s="$SYM" '$3==s{print $1; exit}')"
[ -n "$ADDR" ] || { echo "error: symbol $SYM not found in $ELF" >&2; exit 1; }
ADDR_UPPER="$(echo "$ADDR" | tr '[:lower:]' '[:upper:]')"
echo "watching $SYM @ 0x$ADDR  (interval ${INTERVAL}s, Ctrl-C to stop)"

SCRIPT="$(mktemp)"
trap 'rm -f "$SCRIPT"; echo; exit 0' INT TERM
printf 'si SWD\nspeed %s\nconnect\nmem16 0x%s,1\nqc\n' "$SPEED" "$ADDR" > "$SCRIPT"

while true; do
  hex="$(JLinkExe -device "$DEVICE" -if SWD -speed "$SPEED" -NoGui 1 \
            -CommanderScript "$SCRIPT" 2>/dev/null \
        | awk -v a="$ADDR_UPPER" 'index($0, a" =")>0{print $3; exit}')"
  if [ -n "$hex" ]; then
    v=$((16#$hex)); [ "$v" -ge 32768 ] && v=$((v - 65536))   # int16 sign
    awk -v v="$v" -v t="$(date +%H:%M:%S)" 'BEGIN{printf "%s  %6.1f C\n", t, v/10}'
  else
    echo "$(date +%H:%M:%S)  (read failed — probe busy or disconnected?)"
  fi
  sleep "$INTERVAL"
done
