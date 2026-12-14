#!/usr/bin/env bash
#
# host_test.sh — compile the treatment sequencer (src/treat_seq.c) with the PC's
# compiler and step it through the cases of section 6 of the Rev A requirements.
# No board, J-Link or logic analyser needed. Runs three builds: the default
# (bring-up ceiling), the full ceiling (-DHV_MONO_FULL_CEILING=1) and the other
# setting of the lockout option (-DLOCKOUT_DISCARDS_PRESS=1).
#
# Usage:  tools/host_test.sh        exit status 0 = every check passed
#
# This checks the logic and the tick counts only, not pins or timers.

set -eu
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
CC="${CC:-gcc}"
rc=0
for flag in "" "-DHV_MONO_FULL_CEILING=1" "-DLOCKOUT_DISCARDS_PRESS=1"; do
  "$CC" -std=c99 -Wall -Wextra -Werror $flag -I"$REPO/src" \
        "$REPO/src/treat_seq.c" "$REPO/test/host/test_treat_seq.c" -o "$OUT/t"
  "$OUT/t" || rc=1
  echo
done
exit $rc
