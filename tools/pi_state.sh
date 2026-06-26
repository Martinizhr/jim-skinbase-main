#!/usr/bin/env bash
#
# pi_state.sh — live read of the Pi-control state over the J-Link.
#
# Decodes the firmware's debug globals for the Pi-driven control logic:
#   PiEN gating, PiPWM duty measurement -> PWM-DAC duty, and PiTreatEn -> RLY.
# No UART needed; uses the SWD probe. Addresses are re-derived from firmware.elf
# each launch, so it survives rebuilds.
#
# Usage:   tools/pi_state.sh [interval_s]   (omit interval = single snapshot)
# Stop:    Ctrl-C
#
# Each sample opens its own J-Link session (~0.5 s), so the probe is busy while
# this runs — stop it before flashing.

set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ELF="$REPO/.pio/build/custom_ra6t1/firmware.elf"
NM="$HOME/.platformio/packages/toolchain-gccarmnoneeabi/bin/arm-none-eabi-nm"
[ -x "$NM" ] || NM="arm-none-eabi-nm"
DEVICE="R7FA6T1AD"; SPEED=1000
INTERVAL="${1:-}"

command -v JLinkExe >/dev/null 2>&1 || { echo "error: JLinkExe not found" >&2; exit 1; }
[ -f "$ELF" ] || { echo "error: $ELF not found — build first (pio run)" >&2; exit 1; }

# symbol -> address (hex)
addr() { "$NM" "$ELF" | awk -v s="$1" '$3==s{print $1; exit}'; }
A_PIEN=$(addr g_pien);            A_SIGEN=$(addr g_signals_enabled)
A_TREAT=$(addr g_treaten);        A_RLY=$(addr g_rly)
A_PERM=$(addr g_pipwm_permille);  A_PER=$(addr g_pipwm_period)
A_HIGH=$(addr g_pipwm_high);      A_DAC=$(addr g_dac_duty)
for v in A_PIEN A_SIGEN A_TREAT A_RLY A_PERM A_PER A_HIGH A_DAC; do
  [ -n "${!v}" ] || { echo "error: a g_* symbol was not found in $ELF" >&2; exit 1; }
done

SCRIPT="$(mktemp)"; trap 'rm -f "$SCRIPT"; echo; exit 0' INT TERM
{ echo "si SWD"; echo "speed $SPEED"; echo "connect"
  echo "mem8 0x$A_PIEN,1";  echo "mem8 0x$A_SIGEN,1"
  echo "mem8 0x$A_TREAT,1"; echo "mem8 0x$A_RLY,1"
  echo "mem32 0x$A_PERM,1"; echo "mem32 0x$A_PER,1"
  echo "mem32 0x$A_HIGH,1"; echo "mem32 0x$A_DAC,1"; echo "qc"; } > "$SCRIPT"

read_one() {
  local out; out="$(JLinkExe -device "$DEVICE" -if SWD -speed "$SPEED" -NoGui 1 \
                     -CommanderScript "$SCRIPT" 2>/dev/null)"
  # pull the value after each "ADDR = VALUE"
  val() { echo "$out" | awk -v a="${1^^}" 'toupper($0) ~ a" =" {print $3; exit}'; }
  local pien sigen treat rly perm per high dac
  pien=$(val "$A_PIEN"); sigen=$(val "$A_SIGEN"); treat=$(val "$A_TREAT"); rly=$(val "$A_RLY")
  perm=$(val "$A_PERM"); per=$(val "$A_PER"); high=$(val "$A_HIGH"); dac=$(val "$A_DAC")
  [ -n "$pien" ] || { echo "$(date +%H:%M:%S)  (read failed — probe busy/disconnected?)"; return; }
  awk -v t="$(date +%H:%M:%S)" \
      -v pien=$((16#$pien)) -v sigen=$((16#$sigen)) -v treat=$((16#$treat)) -v rly=$((16#$rly)) \
      -v perm=$((16#$perm)) -v per=$((16#$per)) -v dac=$((16#$dac)) 'BEGIN{
    en   = pien  ? "ENABLED " : "disabled";
    sig  = sigen ? "driving" : "LOW   ";
    mode = treat ? "Monopolar" : "Bipolar ";
    rlys = rly   ? "HIGH" : "LOW ";
    pduty = perm/10.0;
    dacp  = dac/20000.0*100.0;          # 20000 counts = 100%
    fr = (per>0) ? 20000000.0/per : 0;  # 20 MHz / period_counts
    printf "%s  PiEN=%s sig=%s | PiTreatEn=%s RLY=%s | PiPWM=%5.1f%% (%.0fHz) -> DAC=%5.1f%%\n",
           t, en, sig, mode, rlys, pduty, fr, dacp;
  }'
}

if [ -z "$INTERVAL" ]; then read_one; else
  echo "watching Pi-control state (interval ${INTERVAL}s, Ctrl-C to stop)"
  while true; do read_one; sleep "$INTERVAL"; done
fi
