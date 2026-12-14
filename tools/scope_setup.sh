#!/usr/bin/env bash
# One-time setup for the Hantek 6074BC USB oscilloscope (USB id 04b5:6cde).
#
# Installs the open Python driver "hantek-linux" (github.com/Umpil/
# hantek-6074bd-1025g-linux, MIT, pinned commit; it only reads the scope's
# calibration, it never writes flash) into its own Python environment under
# ~/.local/share/jim-scope. tools/scope.py uses that environment.
#
# The USB access rule needs root once; this script prints the command.
set -euo pipefail

BASE="$HOME/.local/share/jim-scope"
REPO_URL="https://github.com/Umpil/hantek-6074bd-1025g-linux"
COMMIT="a6980bbc45c6e3a1e5308cae6f1326e21a99b561"
PY="${PYTHON:-/usr/bin/python3}"

mkdir -p "$BASE"
if [ ! -d "$BASE/hantek-linux/.git" ]; then
  git clone -q "$REPO_URL" "$BASE/hantek-linux"
fi
git -C "$BASE/hantek-linux" fetch -q origin || true
git -C "$BASE/hantek-linux" checkout -q "$COMMIT"

[ -x "$BASE/venv/bin/python" ] || "$PY" -m venv "$BASE/venv"
"$BASE/venv/bin/pip" install -q --upgrade pip
"$BASE/venv/bin/pip" install -q "$BASE/hantek-linux" matplotlib
echo "driver installed: $("$BASE/venv/bin/pip" show hantek-linux | sed -n 's/^Version: //p') @ ${COMMIT:0:7}"

RULE=/etc/udev/rules.d/70-hantek-usb.rules
if [ ! -f "$RULE" ]; then
  cat <<'MSG'

USB access rule missing. Run once (needs your password), then re-plug the scope:

  echo 'SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="04b5", ATTR{idProduct}=="6cde", GROUP="plugdev", MODE="0660"' | sudo tee /etc/udev/rules.d/70-hantek-usb.rules
  sudo udevadm control --reload-rules && sudo udevadm trigger
MSG
else
  echo "USB access rule present: $RULE"
fi
