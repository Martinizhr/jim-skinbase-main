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
A_HV=$(addr g_hv_mv);             A_LHRH=$(addr g_lhrh_duty_pm)
A_FS=$(addr g_fs_state);          A_PERMIT=$(addr g_treatment_permit)
A_PS=$(addr g_ps_state);          A_SDP=$(addr g_sd);   A_HVDC=$(addr g_hvdc)
for v in A_PIEN A_SIGEN A_TREAT A_RLY A_PERM A_PER A_HIGH A_DAC A_HV A_LHRH \
         A_FS A_PERMIT A_PS A_SDP A_HVDC; do
  [ -n "${!v}" ] || { echo "error: a g_* symbol was not found in $ELF" >&2; exit 1; }
done

SCRIPT="$(mktemp)"; trap 'rm -f "$SCRIPT"; echo; exit 0' INT TERM
{ echo "si SWD"; echo "speed $SPEED"; echo "connect"
  echo "mem8 0x$A_PIEN,1";  echo "mem8 0x$A_SIGEN,1"
  echo "mem8 0x$A_TREAT,1"; echo "mem8 0x$A_RLY,1"
  echo "mem32 0x$A_PERM,1"; echo "mem32 0x$A_PER,1"
  echo "mem32 0x$A_HIGH,1"; echo "mem32 0x$A_DAC,1"
  echo "mem32 0x$A_HV,1";   echo "mem32 0x$A_LHRH,1"
  echo "mem8 0x$A_FS,1";    echo "mem8 0x$A_PERMIT,1"
  echo "mem8 0x$A_PS,1";    echo "mem8 0x$A_SDP,1"; echo "mem8 0x$A_HVDC,1"; echo "qc"; } > "$SCRIPT"

read_one() {
  local out; out="$(JLinkExe -device "$DEVICE" -if SWD -speed "$SPEED" -NoGui 1 \
                     -CommanderScript "$SCRIPT" 2>/dev/null)"
  # pull the value after each "ADDR = VALUE"
  val() { echo "$out" | awk -v a="${1^^}" 'toupper($0) ~ a" =" {print $3; exit}'; }
  local pien sigen treat rly perm per high dac hv lhrh fs permit ps sd hvdc
  pien=$(val "$A_PIEN"); sigen=$(val "$A_SIGEN"); treat=$(val "$A_TREAT"); rly=$(val "$A_RLY")
  perm=$(val "$A_PERM"); per=$(val "$A_PER"); high=$(val "$A_HIGH"); dac=$(val "$A_DAC")
  hv=$(val "$A_HV"); lhrh=$(val "$A_LHRH")
  fs=$(val "$A_FS"); permit=$(val "$A_PERMIT"); ps=$(val "$A_PS"); sd=$(val "$A_SDP"); hvdc=$(val "$A_HVDC")
  [ -n "$pien" ] || { echo "$(date +%H:%M:%S)  (read failed — probe busy/disconnected?)"; return; }
  awk -v t="$(date +%H:%M:%S)" \
      -v pien=$((16#$pien)) -v sigen=$((16#$sigen)) -v treat=$((16#$treat)) -v rly=$((16#$rly)) \
      -v perm=$((16#$perm)) -v per=$((16#$per)) -v dac=$((16#$dac)) \
      -v hv=$((16#$hv)) -v lhrh=$((16#$lhrh)) \
      -v fs=$((16#$fs)) -v permit=$((16#$permit)) -v ps=$((16#$ps)) -v sd=$((16#$sd)) -v hvdc=$((16#$hvdc)) 'BEGIN{
    en   = pien  ? "ENABLED " : "disabled";
    fsw  = fs ? "released" : "PRESSED ";           # P410 low = pressed
    prm  = permit ? "PERMIT" : "no-permit";
    split("OFF UP_SD UP_HVDC ON DN_HVDC DN_SD", psn, " "); pss = (ps in psn)? psn[ps+1] : ps;
    sig  = sigen ? "driving" : "LOW   ";
    mode = treat ? "Monopolar" : "Bipolar ";
    rlys = rly   ? "HIGH" : "LOW ";
    sds  = sd ? "shutdown" : "run";                # g_sd: 1=high/shutdown 0=low/run
    hvs  = hvdc ? "ON" : "off";
    pduty = perm/10.0;
    dacp  = dac/120000.0*100.0;          # 120000 counts = 100% (1 kHz @ 120 MHz)
    fr = (per>0) ? 120000000.0/per : 0;  # PCLKD 120 MHz / period_counts
    printf "%s  PiEN=%s FS=%s %s PS=%s SD=%s HVDC=%s | sig=%s mode=%s RLY=%s | PiPWM=%5.1f%% (%.0fHz) -> HV=%.2fV DAC=%4.1f%% LH/RH=%4.1f%%\n",
           t, en, fsw, prm, pss, sds, hvs, sig, mode, rlys, pduty, fr, hv/1000.0, dacp, lhrh/10.0;
  }'
}

if [ -z "$INTERVAL" ]; then read_one; else
  echo "watching Pi-control state (interval ${INTERVAL}s, Ctrl-C to stop)"
  while true; do read_one; sleep "$INTERVAL"; done
fi
