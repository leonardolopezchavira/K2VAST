#!/usr/bin/env bash
# Prints the part of CHANGELOG.md for one version:  tools/release-notes.sh 0.1.0
set -euo pipefail
cd "$(dirname "$0")/.."
notes=$(awk -v h="## $1" '/^## /{on=($0==h);next} on' CHANGELOG.md)
[ -n "$notes" ] || { echo "CHANGELOG.md has nothing for $1" >&2; exit 1; }
printf '%s\n' "$notes"
