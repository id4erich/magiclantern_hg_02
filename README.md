About this fork
===============

This repository is a fork of Danne's Magic Lantern build
[dannephoto/magiclantern_hg_02](https://github.com/dannephoto/magiclantern_hg_02)
(the "crop mood" build widely used on the Canon EOS M), forked at commit `7a401f7`.
All credit for Magic Lantern and the crop_rec / crop mood work goes to the original
authors. This fork adds focus improvements for the **Canon EOS M** (EOSM.202) on the
`eosm-af` branch. Tested on one camera with one lens, see
[Test results](#test-results) and [Known limits](#known-limits) — use at your own risk.

### Improvements in this fork

**New module `af_eosm` (Focus menu → "EOS M AF")** — `modules/af_eosm/`

- Before recording: half-shutter runs Canon one-shot AF, also in crop_rec presets (x5
  preview), and the result is shown on screen ("AF OK" / "AF failed").
- **AF while recording** (off by default): half-shutter runs Canon AF while recording RAW in
  x5. Canon's AF needs two things that crop mood normally turns off for speed, so this
  option overrides them for the clip: mlv_lite "Small hacks" (stops Canon's LiveView tasks)
  and crop_rec "Brighten LV method" = AeWb (leaves the AF data too dark at 10-12 bit).
  Expect shorter recording times.
- All options are explained in [Menu settings](#menu-settings).
- Don't combine it with
  mlv_lite "Rec trigger = Half-shutter".

**Core focus fixes** (`src/focus.c`, `src/lens.c`)

These only matter for lenses that ML can drive, see [Known limits](#known-limits).

- `lens_focus()` now says why the lens doesn't move (lens in MF / continuous or Movie
  Servo AF on). Before, rack focus and focus stacking just did nothing.
- Steps that were skipped (picture being taken) or not confirmed are reported as
  failures instead of being counted as moved; sending stops after a timeout or soft limit.
- Focus stacking returns to the real start position, restores the drive mode when
  pre-focus fails, and its waits can be cancelled with MENU (no more hangs).
- Rack focus keeps its end point consistent when a move stops early.
- The wheel / step focus queue is signed (opposite clicks cancel) and cleared on stop.

### Menu settings

Open the ML menu in LiveView by holding the trash (down) button or tapping the screen with
two fingers. Inside it, MENU goes back. If an item marked *advanced* is missing, select
**Advanced...** at the end of that submenu.

#### Quick setup: autofocus while recording RAW

1. **Modules** tab: enable `crop_rec`, `mlv_lite` and `af_eosm`, then restart the camera.
2. Canon menu: focus mode **AF**, AF method **FlexiZone - Single**, Movie Servo AF **Disable**.
3. **Focus → EOS M AF**: ON.
4. Open its submenu and set **AF while recording**: ON.
5. Record, then hold the half-shutter until "AF OK" appears.

Leave **Small hacks** and **Brighten LV method** at their defaults, the module overrides them
while recording.

#### Focus → EOS M AF

Works in movie mode LiveView. Default: OFF.

| Option | Values | Default | What it does |
|---|---|---|---|
| **EOS M AF** | OFF / ON | OFF | Enables the module. OFF gives the stock behaviour. |
| **AF while recording** | OFF / ON | OFF | ON: half-shutter runs Canon AF while recording in a crop preset. OFF: half-shutter is blocked while recording, so focus can't change by accident. ON lowers the card write speed, so clips may be shorter. |
| **AF in crop (x1 switch)** | OFF / ON | OFF | Switches to the x1 view for AF before recording. It had no effect on camera and AF works without it; leave it OFF. |
| **AF timeout** | 0.5 - 3.0 s | 3.0 s | How long to wait for the AF result. Only used with the x1 switch. |
| **Debug keys** | OFF / ON | OFF | Shows raw button codes and the AF result, for bug reports. |
| **Boot log** | OFF / ON | OFF | Logs what LiveView and the display do in the first minute after power on to `ML/LOGS/BOOTLOG.TXT`, and saves the image registers (`ML/LOGS/*.REG`, 256 KB per start), to find the cause of a black screen at startup. Works even if EOS M AF is OFF. |

On-screen messages:

| Message | Meaning |
|---|---|
| `AF OK` | Canon reported focus. |
| `AF failed` | Canon could not focus. Try a brighter or more detailed subject. |
| `AF while recording is OFF` | Half-shutter was blocked because you are recording with AF while recording = OFF. |
| `Set the camera to AF` (menu) | The camera is in MF. |
| `Disable Movie Servo AF` (menu) | Servo AF is on; this module stays out of its way. |

#### Settings that AF while recording overrides

These belong to other modules. With **AF while recording = ON** (and the lens not in MF)
they are overridden for each clip; your stored values are not changed.

| Setting | Default | Normal purpose | With AF while recording |
|---|---|---|---|
| Movie → RAW video → **Small hacks** *(advanced)* | More | Stops Canon tasks for faster card writes, which also stops AF | Acts as OFF |
| Movie → Crop mood → **Brighten LV method** *(advanced)* | AeWb | Brightens the 10/11/12-bit preview; AeWb leaves the AF data dark, EVF corrects it too | Acts as EVF |

The ML menu describes EVF as less stable than AeWb, so check your first clips for corrupted
frames. If clips stop too early, use a lower resolution or bit depth, or turn AF while
recording OFF and focus before recording.

#### Other settings that affect focus

| Setting | Recommended | Why |
|---|---|---|
| Movie → RAW video → **Rec trigger** | OFF | Its half-shutter modes share the button with AF. |
| Movie → Customize buttons → **Half-Shutter** | OFF | Its zoom and Focus aid functions share the button with AF. |

#### Black screen after power on

On some starts the screen stays black (also seen before this fork's changes). Boot logs show
that the camera keeps running at 24 fps, but the picture is black after crop mood's last switch
to x5. The cause is not known. When the picture stays black for a second, crop_rec now switches
LiveView again, up to 3 times. In the one logged case since then, the picture came back after the
first try, about 3 seconds after the switch. New in release v3.

With the lens cap on, LiveView may flicker a few times, because that looks like a black screen.

Movie → Crop mood → **LV startup delay** *(advanced, default OFF)* waits 1.1 s before the first
switch to x5. It is an untested experiment.

### Test results

Canon EOS M (firmware 2.0.2), EF-M 15-45 STM, 4.2K 1x3 preset, 12-bit:

| Test | Result |
|---|---|
| Release v2, complete zip: boot | works |
| Black screen recovery after power on (release v3 modules) | worked the one time it was needed, in 8 starts |
| Half-shutter AF while recording RAW with release v3 | not tested again; the AF code is the same as in v2 |
| Half-shutter AF before recording, in x5 | works |
| Half-shutter AF while recording RAW, in x5 (release v2), with Small hacks = OFF and Brighten LV method = EVF set by hand | works |
| The same with both at their defaults (More, AeWb), and with Small hacks = ON | works |
| Moving the lens with ML commands | does not work |
| Dropped frames with AF while recording | none in three clips (25.5 s, 17.8 s and 16.1 s, 1424 frames, 1280x1632, 23.976 fps) |
| Corrupted frames in these clips | none found; every frame was decoded and checked for tearing, bands and flicker (very small shifts could be missed) |
| Maximum clip length | not checked |

### Known limits

- **ML can't move the lens on the EOS M** (tested with the EF-M 15-45 STM). The camera
  confirms every focus command, but the lens stays where it is; only Canon's own AF moves it.
  So there is no button-driven manual focus in this fork, and **rack focus and focus stacking
  don't work with this lens** either. Other lenses are untested.
- AF while recording needs Canon tasks that crop mood normally stops, so clips may be shorter.
  Three clips of 16 to 25 s had no dropped or corrupted frames; the maximum length
  has not been checked.

### Build environment (`docker/`)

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
