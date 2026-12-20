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

# Zip the app for sharing (ditto keeps the app's permissions and signatures intact).
APP="$OUT/Mac/Quaker3D_Unreal.app"
if [ -d "$APP" ]; then
  ZIP="$OUT/Quaker3D_Unreal-mac.zip"; rm -f "$ZIP"
  ditto -c -k --sequesterRsrc --keepParent "$APP" "$ZIP"
  echo "Zipped for download: $ZIP"
  echo "To add it to the website's release (needs the GitHub CLI, signed in):"
  echo "  gh release upload unreal-v0.1 \"$ZIP\" --repo willowbrown/Quaker3D --clobber"
fi
