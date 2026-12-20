#!/bin/bash
# Starts a Quaker 3D dedicated server on this Mac: the game with no window, no sound and no player of its own.
# Usage:  start-dedicated-server.command  [coop|pvp|team]     (default: coop)
# Players join from Multiplayer in the game, from the LAN list, or by typing this Mac's address (port 7777, UDP).
MODE="${1:-coop}"
case "$MODE" in coop) EXTRA="-host=coop -level=1";; pvp) EXTRA="-host=pvp -level=5";; team) EXTRA="-host=team";; *) echo "Use coop, pvp or team"; exit 1;; esac
HERE="$(cd "$(dirname "$0")" && pwd)"
for APP in "${Q3_APP:-}" "$HERE/Quaker3D_Unreal.app" "$HOME/Quaker3D_Unreal_Build/Mac/Quaker3D_Unreal.app" "/Applications/Quaker3D_Unreal.app"; do
  [ -n "$APP" ] && [ -d "$APP" ] && break; APP=""
done
[ -n "$APP" ] || { echo "Quaker3D_Unreal.app not found. Build it first with Mac/build-mac.sh, or set Q3_APP to its path."; exit 1; }
BIN="$(ls "$APP"/Contents/MacOS/Quaker3D_Unreal* 2>/dev/null | head -1)"   # UE names it Quaker3D_Unreal-Mac-Shipping
[ -x "$BIN" ] || { echo "No game program inside $APP"; exit 1; }
xattr -dr com.apple.quarantine "$APP" 2>/dev/null
LOG="$HOME/Quaker3D_dedicated_server.log"
pkill -f "Quaker3D_Unreal.*-dedicated" 2>/dev/null; sleep 1
nohup "$BIN" "/Engine/Maps/Entry?listen" -dedicated -nullrhi -nosound -nosplash $EXTRA > "$LOG" 2>&1 &
echo "Quaker 3D $MODE server started (process $!). It has no window. Output: $LOG"
echo "Stop it with:  bash \"$HERE/stop-dedicated-server.command\""
