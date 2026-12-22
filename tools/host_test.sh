#!/usr/bin/env bash
#
# host_test.sh — compile the hardware-free code (treatment sequencer
# src/treat_seq.c, LH/RH waveform arithmetic src/drive_wave.c) with the PC's
# compiler and step it through the cases of section 6 of the Rev A requirements
# and through a swept start.
# No board, J-Link or logic analyser needed. Runs both builds: the bring-up
# ceiling (default) and the full ceiling (-DHV_MONO_FULL_CEILING=1).
#
# Usage:  tools/host_test.sh        exit status 0 = every check passed
#
# This checks the logic and the tick counts only, not pins or timers.

set -eu
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
CC="${CC:-gcc}"
rc=0
for flag in "" "-DHV_MONO_FULL_CEILING=1"; do
  "$CC" -std=c99 -Wall -Wextra -Werror $flag -I"$REPO/src" \
        "$REPO/src/treat_seq.c" "$REPO/test/host/test_treat_seq.c" -o "$OUT/t"
  "$OUT/t" || rc=1
  echo
done

# LH/RH waveform arithmetic, including every step of the swept start, for the
# default start frequency (600 kHz) and for the other bench-tested one (650 kHz).
# The arithmetic does not depend on START_SWEEP_ENABLE (that switch only selects
# what main.c does at a start); both settings are compiled here to show it.
for flag in "" "-DSTART_SWEEP_START_HZ=650000U" "-DSTART_SWEEP_ENABLE=0" "-DSTART_SWEEP_ENABLE=1"; do
  echo "=== swept start, ${flag:-default start frequency} ==="
  "$CC" -std=c99 -Wall -Wextra -Werror $flag -I"$REPO/src" \
        "$REPO/src/drive_wave.c" "$REPO/test/host/test_drive_wave.c" -o "$OUT/w"
  "$OUT/w" || rc=1
  echo
done
exit $rc
