#!/bin/bash
# Prints the next version tag from the commits since the last one, or nothing if no release is needed.
set -euo pipefail

last=$(git tag --merged HEAD --list 'v[0-9]*.[0-9]*.[0-9]*' --sort=-version:refname | sed -n 1p)
IFS=. read -r major minor patch <<< "${last#v}"
messages=$(git log --no-merges --format='%B' "$last..HEAD")

breaking='^[a-z]+(\([^)]*\))?!:|^BREAKING CHANGE:'
feature='^feat(\([^)]*\))?:'
fix='^(fix|perf)(\([^)]*\))?:'

if grep -qE "$breaking" <<< "$messages" && [ "$major" -gt 0 ]; then
  echo "v$((major + 1)).0.0"
elif grep -qE "$breaking|$feature" <<< "$messages"; then
  echo "v$major.$((minor + 1)).0"
elif grep -qE "$fix" <<< "$messages"; then
  echo "v$major.$minor.$((patch + 1))"
fi
