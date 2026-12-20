#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Steam launch option for Resident Evil 2:  sh "PATH/TO/re2-access-proton.sh" %command%
# Lets Wine load REFramework and lets Prism find the Linux screen reader bridge.
mod=$(cd "$(dirname "$0")" && pwd)
[ -f "$mod/prism.dll" ] && [ -f "$mod/../dinput8.dll" ] || exec "$@"
export WINEDLLOVERRIDES="dinput8=n,b${WINEDLLOVERRIDES:+;$WINEDLLOVERRIDES}"
export WINEDLLPATH="$mod/wine${WINEDLLPATH:+:$WINEDLLPATH}"
# The DualSense's own volume can rest at 0, and then nothing is felt. Raised while the game runs, put back afterwards.
if [ -f "$mod/pad_volume.py" ] && command -v python3 >/dev/null 2>&1 && ! grep -qs "^haptic_vision=0" "$mod/settings.ini"; then
	env -u LD_LIBRARY_PATH -u LD_PRELOAD -u PYTHONHOME -u PYTHONPATH python3 "$mod/pad_volume.py" $$ >/dev/null 2>&1 &
fi
exec "$@"
