#!/bin/zsh
# Builds the Mac app into Saved/Packages/Mac.
set -e
cd "$(dirname "$0")/.."
"/Users/Shared/Epic Games/UE_5.9/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$PWD/SkyDreamer.uproject" -platform=Mac -clientconfig=Shipping -map=/Game/Maps/Fjord \
  -build -cook -stage -pak -package -archive -archivedirectory="$PWD/Saved/Packages" \
  -unattended -utf8output -nop4
cd Saved/Packages/Mac
rm -rf "Sky Dreamer.app"
mv SkyDreamer-Mac-Shipping.app "Sky Dreamer.app"
# Unreal names the menu bar entry after the executable, and changing it breaks the signature.
/usr/libexec/PlistBuddy -c 'Set :CFBundleName Sky Dreamer' "Sky Dreamer.app/Contents/Info.plist"
codesign --force --sign - --preserve-metadata=entitlements "Sky Dreamer.app"
