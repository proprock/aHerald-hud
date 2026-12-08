#!/bin/sh
# Copies the HUD protocol fixtures from an aHerald checkout (default: ../aHerald), so the host
# tests check this firmware against the snapshots aHerald itself tests, and against the screenshot
# reply that aHerald's reference encoder writes (HUD-018), the show request and answer (HUD-019) and
# the diagnostics and debug log requests and answers (HUD-059).
set -eu
src=${1:-../aHerald}/tests/fixtures/hud
dest="$(dirname "$0")/../test/fixtures"
cp "$src"/*.json "$dest/"
mkdir -p "$dest/shot"
cp "$src"/shot/frame.pgm "$src"/shot/request.txt "$src"/shot/reply.txt "$dest/shot/"
mkdir -p "$dest/show"
cp "$src"/show/request.txt "$src"/show/shown.txt "$dest/show/"
mkdir -p "$dest/diag"
cp "$src"/diag/request.txt "$src"/diag/reply.txt "$dest/diag/"
mkdir -p "$dest/log"
cp "$src"/log/request.txt "$src"/log/reply.txt "$dest/log/"
mkdir -p "$dest/networks"
cp "$src"/networks/*.txt "$dest/networks/"
