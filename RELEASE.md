# Releasing the firmware

Only with the owner's explicit go-ahead: tagging, publishing the draft and the Sticky Playground
registry pull request (aHerald's AH-332) each need it.

The version number follows the owner's rule (2026-12-04), the same as aHerald's: from `0.N.M`, a
release with F features and B bug fixes is `0.(N+F).(M+B)`, and neither number is reset. Count the
tickets the release ships, from their Conventional Commit type (`feat` a feature, `fix` a bug fix);
a fix to a feature in the same release is part of it; documentation, tests, CI and chores count for
nothing. Example: 0.2.0 with eighteen features and one fix becomes 0.20.1.

1. On a `chore/release-X.Y.Z` branch from an up-to-date `master`: set `version.txt` to `X.Y.Z` (the
   firmware reports it in its hello) and turn `## [Unreleased]` in `CHANGELOG.md` into
   `## [X.Y.Z] - YYYY-MM-DD` with the aHerald version it needs; add a fresh `## [Unreleased]` and the
   compare links. Run the checks in `AGENTS.md`, open a pull request and merge it after CI passes.
2. Tag the merge commit on `master` and push the tag:

   ```sh
   git switch master && git pull --ff-only
   git tag -a vX.Y.Z -m "aHerald HUD vX.Y.Z"
   git push origin vX.Y.Z
   ```

3. The `Release` workflow checks that the tag is on `master` and matches `version.txt` and a
   `CHANGELOG.md` section, runs the host tests, builds the firmware without the debug log (`-DAHUD_DEBUG_LOG=OFF`; every
   other build keeps it, HUD-075) and drafts a GitHub release with
   `aherald-hud-vX.Y.Z.bin` (bootloader, partition table and app merged from 0x0; NVS lies after
   the app at 0x800000, so the image never covers it, HUD-039) and its `.sha256`, with the
   changelog section as notes.
4. Flash the draft's image on a Sticky and check it boots, shows data over USB and answers buttons
   and touch:

   ```sh
   sha256sum -c aherald-hud-vX.Y.Z.bin.sha256
   esptool.py --chip esp32s3 -p /dev/ttyACM0 read_flash 0x800000 0x6000 sticky-nvs-YYYYMMDD.bin
   esptool.py --chip esp32s3 -p /dev/ttyACM0 write_flash 0x0 aherald-hud-vX.Y.Z.bin
   ```

   The settings are always saved by hand before flashing (owner, 2026-12-04): the NVS dump goes to
   the repository root, where `.gitignore` keeps `sticky-nvs*.bin` out of commits, and is written
   back at 0x800000 if anything went wrong. A Sticky still on 0.20.2 or older keeps NVS at 0x9000:
   move it as README's Install says.

   On a provisioned Sticky, check too that the saved networks, the token and the city are still
   there after the flash.

5. Publish the draft. Record the release in `DONE.md` (version, date, image size, the check of
   step 4) and, if aHerald needs to know, in aHerald's `DONE.md`.
