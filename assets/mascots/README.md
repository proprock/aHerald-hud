# Mascots

One image per harness that reports usage (`claude`, `codex`), as `<harness>.pgm`: a square 8-bit
binary greyscale PGM (P5, maxval 255) at any resolution, ideally 800 x 800 or more. The build
(`scripts/mascots.py`) scales each to 120, 200, 240 and 400 pixels (a quarter and half of the screen
height in landscape and portrait) and reduces it to the panel's four grey levels.

The current files are drafts until the final art (HUD-011): pixel-art figures the owner generated
with Google Gemini in December 2026 and converted from 2048 x 2048 JPEG to 800 x 800 greyscale.
Google's terms leave the generated output to the user, so they are part of this project and used
under its license. The host tests do not use them: they draw from the frames in
`test/fixtures/mascots`. Record the final art's origin and license here and in `NOTICE.md`. Grey levels need a
full greyscale refresh of the panel, which partial refresh cannot keep (see `TODO.md`).
