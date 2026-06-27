#!/usr/bin/env bash
#
# sync_fsp_support.sh — keep the out-of-package board support under version control.
#
# The FSP variant (CUSTOM_RA6T1) and the renesas-ra builder patches live in the
# installed PlatformIO packages under ~/.platformio, NOT in this repo, so they are
# lost on a package/framework reinstall or on another machine. This script
# snapshots them into vendor/ (tracked in git) and can restore them.
#
#   tools/sync_fsp_support.sh save      # live install -> repo vendor/  (default)
#   tools/sync_fsp_support.sh restore   # repo vendor/ -> live install  (re-apply)
#   tools/sync_fsp_support.sh diff      # show differences, change nothing
#
# After a clean framework install, run `restore` then `pio run -t clean && pio run`.

set -eu
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIO="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
VARIANT_LIVE="$PIO/packages/framework-renesas-fsp/variants/CUSTOM_RA6T1"
BUILDER_LIVE="$PIO/platforms/renesas-ra/builder"
VENDOR="$REPO/vendor"
MODE="${1:-save}"

# pairs of "live path" "vendor-relative path"
PAIRS=(
  "$VARIANT_LIVE"                  "fsp-variant/CUSTOM_RA6T1"
  "$BUILDER_LIVE/frameworks/fsp.py" "builder/frameworks/fsp.py"
  "$BUILDER_LIVE/main.py"           "builder/main.py"
)

copy() { # src dst  -- HARDLINK (cp -al / ln) so the snapshot shares inodes with
         #              the live install; edits on either side stay in sync and a
         #              re-run re-establishes links broken by a git checkout/edit.
         #              (live + vendor are on the same filesystem, so -l works.)
  local src="$1" dst="$2"
  mkdir -p "$(dirname "$dst")"
  if [ -d "$src" ]; then rm -rf "$dst"; cp -al "$src" "$dst"
  else ln -f "$src" "$dst"; fi
}

case "$MODE" in
  save)
    for ((i=0; i<${#PAIRS[@]}; i+=2)); do
      live="${PAIRS[i]}"; vend="$VENDOR/${PAIRS[i+1]}"
      [ -e "$live" ] || { echo "WARN: missing live $live" >&2; continue; }
      copy "$live" "$vend"; echo "saved  $live -> ${PAIRS[i+1]}"
    done ;;
  restore)
    for ((i=0; i<${#PAIRS[@]}; i+=2)); do
      live="${PAIRS[i]}"; vend="$VENDOR/${PAIRS[i+1]}"
      [ -e "$vend" ] || { echo "WARN: missing vendor $vend" >&2; continue; }
      copy "$vend" "$live"; echo "restored ${PAIRS[i+1]} -> $live"
    done ;;
  diff)
    for ((i=0; i<${#PAIRS[@]}; i+=2)); do
      live="${PAIRS[i]}"; vend="$VENDOR/${PAIRS[i+1]}"
      echo "## ${PAIRS[i+1]}"; diff -ruN "$vend" "$live" || true
    done ;;
  *) echo "usage: $0 {save|restore|diff}" >&2; exit 2 ;;
esac
