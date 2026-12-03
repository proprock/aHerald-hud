# Mascots

One image per harness that reports usage (`claude`, `codex`), as `<harness>.pgm`: a square 8-bit
binary greyscale PGM (P5, maxval 255) at any resolution, ideally 800 x 800 or more. The build
(`scripts/mascots.py`) scales each to 120, 200, 240 and 400 pixels (a quarter and half of the screen
height in landscape and portrait) and reduces it to the panel's four grey levels.

The current files are placeholders: black frames on white, drawn for this project (MIT). Replace
them with licensed art and record its origin and license here and in `NOTICE.md`. Grey levels need a
full greyscale refresh of the panel, which partial refresh cannot keep (see `TODO.md`).
