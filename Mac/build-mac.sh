#!/bin/bash
# Builds the Mac version of Quaker3D_Unreal, which includes the dedicated-server mode.
# Run this on the Mac, from Terminal:  bash Mac/build-mac.sh
# Needs Unreal Engine 5.9 (Epic Games Launcher) and Xcode with its command line tools installed.
# If Unreal is somewhere else:  UE_ROOT="/path/to/UE_5.9" bash Mac/build-mac.sh
set -e
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${OUT_DIR:-$HOME/Quaker3D_Unreal_Build}"
[ -x "$UE/Engine/Build/BatchFiles/RunUAT.sh" ] || { echo "Unreal Engine 5.9 not found at: $UE  (set UE_ROOT to its folder)"; exit 1; }
"$UE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$HERE/Quaker3D_Unreal.uproject" -noP4 -platform=Mac -clientconfig=Shipping \
  -build -cook -stage -pak -package -archive -archivedirectory="$OUT" \
  -map=/Engine/Maps/Entry -utf8output
echo
echo "Done. The game is in: $OUT/Mac/Quaker3D_Unreal.app"
echo "Start a server with:  bash \"$HERE/Mac/start-dedicated-server.command\" coop"
