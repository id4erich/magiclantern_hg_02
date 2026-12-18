About this fork
===============

This repository is a fork of Danne's Magic Lantern build
[dannephoto/magiclantern_hg_02](https://github.com/dannephoto/magiclantern_hg_02)
(the "crop mood" build widely used on the Canon EOS M), forked at commit `7a401f7`.
All credit for Magic Lantern and the crop_rec / crop mood work goes to the original
authors. This fork adds focus improvements for the **Canon EOS M** (EOSM.202) on the
`eosm-af` branch. **On-camera testing has only started** (AF works
before and while recording; the manual lens drive is not confirmed yet) — use at your own risk.

### Improvements in this fork

**New module `af_eosm` (Focus menu → "EOS M AF")** — `modules/af_eosm/`

- Before recording: half-shutter runs Canon one-shot AF, also in crop_rec presets (x5
  preview), and the result is shown on screen ("AF OK" / "AF failed").
- **AF while recording** (off by default): half-shutter runs Canon AF while recording RAW in
  x5. Canon's AF needs two things that crop mood normally turns off for speed, so this
  option overrides them for the clip: mlv_lite "Small hacks" (stops Canon's LiveView tasks)
  and crop_rec "Brighten LV method" = AeWb (leaves the AF data too dark at 10-12 bit).
  Expect shorter recording times.
- Manual focus drive: Up/Down move the lens while recording ("Up/Down (REC only)", the
  default); crop mood doesn't use these keys while recording. Needs an electronic lens
  (EF-M / STM) in AF mode and Movie Servo AF disabled. Left and Right can't be used: the
  EOS M doesn't send usable codes for them in LiveView.
- All options are explained in [Menu settings](#menu-settings).
- Its keys take precedence over crop_rec "Customize buttons". Don't combine it with
  mlv_lite "Rec trigger = Half-shutter".

**Core focus fixes** (`src/focus.c`, `src/lens.c`)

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

Leave Small hacks and Brighten LV method alone, they are handled automatically.

#### Focus → EOS M AF

Works in movie mode LiveView. Default: OFF.

| Option | Values | Default | What it does |
|---|---|---|---|
| **EOS M AF** | OFF / ON | OFF | Enables the module. OFF gives the stock behaviour. |
| **Manual focus keys** | OFF / Up/Down (REC only) / Up/Down / Dial | Up/Down (REC only) | Keys that move the lens motor instead of doing their normal job. *REC only* keeps Up/Down for ISO until you record. Press Down briefly to focus; holding it still opens the ML menu. *Dial* had no effect on camera. **The lens drive is not confirmed on camera yet.** |
| **Steps per press** | 1 - 20 | 1 | Lens steps per key press or dial click. One step may be too small to see; try 5 - 10. |
| **AF while recording** | OFF / ON | OFF | ON: half-shutter runs Canon AF while recording in a crop preset. OFF: half-shutter is blocked while recording, so focus can't change by accident. ON lowers the card write speed, so clips may be shorter. |
| **AF in crop (x1 switch)** | OFF / ON | OFF | Switches to the x1 view for AF before recording. It had no effect on camera and AF works without it; leave it OFF. |
| **AF timeout** | 0.5 - 3.0 s | 3.0 s | How long to wait for the AF result. Only used with the x1 switch. |
| **Debug keys** | OFF / ON | OFF | Shows raw button codes, AF result and lens position, for bug reports. |

On-screen messages:

| Message | Meaning |
|---|---|
| `AF OK` | Canon reported focus. |
| `AF failed - focus manually` | Canon could not focus. Try a brighter or more detailed subject. |
| `Manual focus: use Up/Down` | Half-shutter was blocked because you are recording with AF while recording = OFF. |
| `Focus +5 (pos 123)` | A manual step was sent; `pos` is the lens position before it. |
| `Set lens/camera to AF for ML focus drive` (menu) | The camera is in MF; neither AF nor the lens drive can work. |
| `Disable Movie Servo AF` (menu) | Servo AF is on and blocks the lens drive. |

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
| Focus → Focus Settings → **Step Size** (1 - 3) | 2 (default) | Size of one lens step, for the module, rack focus and focus stacking. |
| Focus → Focus Settings → **Step Wait** | ON (default) | Waits until the lens confirms each step. |
| Focus → Focus Settings → **Step Delay** | 10 ms (default) | Extra pause between steps; raise it for lenses that skip steps. |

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
