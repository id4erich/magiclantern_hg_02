About this fork
===============

This repository is a fork of Danne's Magic Lantern build
[dannephoto/magiclantern_hg_02](https://github.com/dannephoto/magiclantern_hg_02)
(the "crop mood" build widely used on the Canon EOS M), forked at commit `7a401f7`.
All credit for Magic Lantern and the crop_rec / crop mood work goes to the original
authors. This fork adds focus improvements for the **Canon EOS M** (EOSM.202) on the
`eosm-af` branch. It has been built, but **not yet tested on a camera** — use at your
own risk.

### Improvements in this fork

**New module `af_eosm` (Focus menu → "EOS M AF")** — `modules/af_eosm/`

- Before recording, in crop_rec presets (x5 preview): one half-shutter press switches
  to the x1 view, runs Canon one-shot AF, and crop_rec returns to x5. This replaces the
  "double-tap the magnifier, then focus within 2-3 seconds" trick.
- While recording in x5, AF is blocked (it hunts and drops frames) and the arrows are
  suggested instead.
- Manual focus drive: the selected arrows (Left/Right or Up/Down) move the lens one step
  per press, also while recording. Needs an electronic lens (EF-M / STM) in AF mode and
  Movie Servo AF disabled.
- If AF does not confirm focus in time, an on-screen hint points to manual focus.
- Settings: Manual focus keys, Steps per press, AF in crop (x1 switch),
  AF timeout (0.5-3.0 s), Debug keys.
- Its keys take precedence over crop_rec "Customize buttons". Don't combine it with
  mlv_lite "Rec trigger = Half-shutter".

**Core focus fixes** (`src/focus.c`, `src/lens.c`)

- `lens_focus()` now says why the lens doesn't move (lens in MF / continuous or Movie
  Servo AF on). EOS M ships with these enabled, so rack focus and focus stacking used
  to look dead.
- Steps that were skipped (picture being taken) or not confirmed are reported as
  failures instead of being counted as moved; sending stops after a timeout or soft limit.
- Focus stacking returns to the real start position, restores the drive mode when
  pre-focus fails, and its waits can be cancelled with MENU (no more hangs).
- Rack focus keeps its end point consistent when a move stops early.
- The wheel / step focus queue is signed (opposite clicks cancel) and cleared on stop.

**Build environment** (`docker/`)

This tree needs python2, GNU make <= 4.2 and gcc < 10. `docker/Dockerfile` provides
that on Ubuntu 20.04:

    bash docker/build-eosm.sh          # from Git Bash / Linux; builds the EOS M zip
    bash docker/build-eosm.sh clean

Output: `platform/EOSM.202/magiclantern-crop_mood.*.EOSM202.zip`.

### Docs and testing

- **Install and test guide: [docs/eosm-af-install-and-test.md](docs/eosm-af-install-and-test.md)**
- Design: `docs/superpowers/specs/2026-10-30-eosm-af-design.md`
- Short on-camera test checklist: `modules/af_eosm/TESTING.rst`
- Host test for the module's decision logic:
  `gcc -Wall -Werror -o test_decide modules/af_eosm/test_decide.c modules/af_eosm/eosm_af_decide.c && ./test_decide`

License: GPL v2, same as upstream.

---

Magic Lantern
=============

Magic Lantern (ML) is a software enhancement that offers increased
functionality to the excellent Canon DSLR cameras.
  
It's an open framework, licensed under GPL, for developing extensions to the
official firmware.

Magic Lantern is not a *hack*, or a modified firmware, **it is an
independent program that runs alongside Canon's own software**. 
Each time you start your camera, Magic Lantern is loaded from your memory
card. Our only modification was to enable the ability to run software
from the memory card.

ML is being developed by photo and video enthusiasts, adding
functionality such as: HDR images and video, timelapse, motion
detection, focus assist tools, manual audio controls much more.

For more details on Magic Lantern please see [http://www.magiclantern.fm/](http://www.magiclantern.fm/)
