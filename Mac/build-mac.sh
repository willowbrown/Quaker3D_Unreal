#!/bin/bash
# Builds the Mac version of Quaker3D_Unreal, which includes the dedicated-server mode.
# Run this on the Mac, from Terminal:  bash Mac/build-mac.sh
# Needs Unreal Engine (5.5 for Intel Macs, 5.9 for Apple Silicon) from the Epic Games Launcher, and Xcode with its command line tools.
# If Unreal is somewhere else:  UE_ROOT="/path/to/UE_5.9" bash Mac/build-mac.sh
set -e
UE="${UE_ROOT:-}"
if [ -z "$UE" ]; then for V in 5.5 5.9 5.6 5.7 5.8 5.4; do [ -x "/Users/Shared/Epic Games/UE_$V/Engine/Build/BatchFiles/RunUAT.sh" ] && { UE="/Users/Shared/Epic Games/UE_$V"; break; }; done; fi
# On an Intel Mac you can force the architecture if the build picks the wrong one:  ARCH=x86_64 bash Mac/build-mac.sh
ARCHARG=""; [ -n "${ARCH:-}" ] && ARCHARG="-specifiedarchitecture=$ARCH"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${OUT_DIR:-$HOME/Quaker3D_Unreal_Build}"
[ -n "$UE" ] && [ -x "$UE/Engine/Build/BatchFiles/RunUAT.sh" ] || { echo "Unreal Engine not found (looked for 5.4 to 5.9 in /Users/Shared/Epic Games). Set UE_ROOT to its folder."; exit 1; }
"$UE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$HERE/Quaker3D_Unreal.uproject" -noP4 -platform=Mac -clientconfig=Shipping \
  -build -cook -stage -pak -package -archive -archivedirectory="$OUT" \
  -map=/Engine/Maps/Entry -utf8output $ARCHARG
echo
echo "Done. The game is in: $OUT/Mac/Quaker3D_Unreal.app"
echo "Start a server with:  bash \"$HERE/Mac/start-dedicated-server.command\" coop"

# Put the game and the dedicated-server scripts together in one folder and zip it for sharing.
APP="$OUT/Mac/Quaker3D_Unreal.app"
if [ -d "$APP" ]; then
  PKG="$OUT/Quaker3D_Unreal-mac"; rm -rf "$PKG"; mkdir -p "$PKG"
  ditto "$APP" "$PKG/Quaker3D_Unreal.app"                       # ditto keeps permissions and signatures intact
  cp "$HERE/Mac/start-dedicated-server.command" "$PKG/Start Dedicated Server.command"
  cp "$HERE/Mac/stop-dedicated-server.command" "$PKG/Stop Dedicated Server.command"
  chmod +x "$PKG"/*.command
  cat > "$PKG/READ ME.txt" <<'TXT'
Quaker 3D (Unreal) for Mac
Play: right-click Quaker3D_Unreal.app and choose Open (the first time only; the app is not signed by Apple).
Dedicated server: right-click "Start Dedicated Server.command" and choose Open. It runs the game with no window, sound or player of its own.
It starts a co-op game. To run deathmatch or Team Battle, open Terminal, drag the .command file in, add a space and type pvp or team, then press Return.
Players join from Multiplayer in the game, from the LAN list, or by typing this Mac's address. The game uses port 7777 (UDP).
Stop it with "Stop Dedicated Server.command".
TXT
  ZIP="$OUT/Quaker3D_Unreal-mac.zip"; rm -f "$ZIP"
  ditto -c -k --sequesterRsrc --keepParent "$PKG" "$ZIP"
  echo "Zipped for download: $ZIP"
  echo "To add it to the website's release (needs the GitHub CLI, signed in):"
  echo "  gh release upload unreal-v0.1 \"$ZIP\" --repo willowbrown/Quaker3D --clobber"
fi
