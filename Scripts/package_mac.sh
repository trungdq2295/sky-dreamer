#!/bin/zsh
# Builds the Mac app into Saved/Packages/Mac.
set -e
cd "$(dirname "$0")/.."
"/Users/Shared/Epic Games/UE_5.9/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$PWD/SkyDreamer.uproject" -platform=Mac -clientconfig=Shipping -map=/Game/Maps/Fjord \
  -build -cook -stage -pak -package -archive -archivedirectory="$PWD/Saved/Packages" \
  -unattended -utf8output -nop4
