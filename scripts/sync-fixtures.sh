#!/bin/sh
# Copies the HUD protocol fixtures from an aHerald checkout (default: ../aHerald), so the host
# tests check this firmware against the snapshots aHerald itself tests, and against the screenshot
# reply that aHerald's reference encoder writes (HUD-018).
set -eu
src=${1:-../aHerald}/tests/fixtures/hud
dest="$(dirname "$0")/../test/fixtures"
cp "$src"/*.json "$dest/"
mkdir -p "$dest/shot"
cp "$src"/shot/frame.pgm "$src"/shot/request.txt "$src"/shot/reply.txt "$dest/shot/"
