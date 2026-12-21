#!/bin/zsh
set -e
cd "$(dirname "$0")/.."
mkdir -p Intermediate
python3 Scripts/fjord_terrain.py Intermediate/fjord.r16
python3 Scripts/make_sounds.py Intermediate/Sounds
python3 Scripts/make_trees.py Intermediate/Trees
python3 Scripts/make_flakes.py Intermediate/Weather
LOG="$PWD/Intermediate/build_fjord.log"
: > "$LOG"
"/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/SkyDreamer.uproject" /Engine/Maps/Entry \
  -ExecutePythonScript="$PWD/Scripts/build_fjord.py" -RenderOffscreen -unattended -nosplash -stdout >> "$LOG" 2>&1 &
EDITOR_PID=$!
# Unreal 5.9 can hang while exiting on this Mac, after the map is already saved.
for i in {1..300}; do
  kill -0 $EDITOR_PID 2>/dev/null || break
  if grep -qE "FJORD BUILT|LogEditorPythonExecuter: Error" "$LOG"; then sleep 10; kill -9 $EDITOR_PID 2>/dev/null || true; break; fi
  sleep 2
done
grep -E "LogPython: Error|FJORD BUILT" "$LOG" | grep -v "LogInit: Display"
grep -q "FJORD BUILT" "$LOG"
