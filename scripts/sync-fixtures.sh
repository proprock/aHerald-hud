#!/bin/sh
# Copies the HUD protocol fixtures from an aHerald checkout (default: ../aHerald), so the host
# tests check this firmware against the snapshots aHerald itself tests.
set -eu
src=${1:-../aHerald}/tests/fixtures/hud
cp "$src"/*.json "$(dirname "$0")/../test/fixtures/"
