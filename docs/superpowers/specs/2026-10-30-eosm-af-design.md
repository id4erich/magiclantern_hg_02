# af_eosm — AF / manual focus module for EOS M RAW video (design)

- Date: 2026-10-30
- Target: Canon EOS M (EOSM.202), based on `dannephoto/magiclantern_hg_02` (commit `7a401f7`)
- Status: implemented, not yet tested on camera

> Module file name is `af_eosm` (directory `modules/af_eosm`, design name "eosm_af").
> ML modules receive keys in alphabetical order, and crop_rec swallows unassigned
> arrows while recording in x5, so this module must sort before crop_rec. Keys used
> by this module take precedence over crop_rec "Customize buttons".

> **Changed after the first camera test (EOS M, 15-45 STM, 4.2K 1x3):** AF works in x5 and
> the x1 switch has no effect, so it is off by default. Left sends the half-shutter code
> and Right a generic code, and the dial gives no reaction, so manual focus uses
> Up/Down (while recording by default). AF while recording is opt-in and works once mlv_lite
> "Small hacks" is off and crop_rec brightens with the EVF method; both modules now ask
> `eosm_af_rec_active()` (weak, 0 without af_eosm), so crop_rec and mlv_lite are modified. Where sections 3 and 4
> differ, this note and `modules/af_eosm/` are current.

## 1. Goal

Get focus quickly and reliably for RAW video (crop_rec + mlv_lite).

- Where AF can work, one half-shutter press runs Canon one-shot AF.
- Where AF does not work or is unreliable, fall back to manual focus: the arrows
  make ML drive the lens motor one step at a time.

Success criteria:

1. In crop_rec presets (x5 preview), one half-press before recording gets AF
   (replaces the "double-tap the magnifier" trick with one button).
2. While recording, the arrows move the lens without breaking RAW recording.
3. When AF fails, an on-screen hint points to manual focus.
4. With the lens in MF or Movie Servo AF enabled, the menu says why it does not work.

## 2. Background

- Continuous AF during RAW recording is not usable on EOS M: it hunts and drops
  frames, so focus must be set before recording (user community reports).
- In x5 crop modes users tap the magnifier twice to drop to the wide x1 view for
  2-3 seconds and run photo-style one-shot AF there.
- Recommended Canon settings: AF method FlexiZone-Single, Movie Servo AF OFF
  (also see crop_rec.c around line 6090).
- On DIGIC 5 cameras crop_rec runs **all presets with an x5 preview**; when not
  recording and back at x1, its polling switches to x5 again (crop_rec.c ~6062).
- Core `set_lv_zoom()` does nothing while recording (`src/shoot.c:727`).
- `lens_focus()` refuses to move the lens with MF or continuous/servo AF.

## 3. Behaviour

Decisions depend only on: recording, preview zoom (`lv_dispsize`), lens MF,
continuous/servo AF, movie mode, ML menu open.

| Situation | Half-shutter | Selected arrows |
|---|---|---|
| Lens MF or servo AF on | not intercepted (Canon default) | not intercepted, menu warning |
| Before recording, x1 preview | not intercepted (Canon AF runs) | drive lens one step |
| Before recording, x5/x10 (crop preset) | **switch to x1 → AF → stop on confirmation or timeout → release**; crop_rec restores x5 | drive lens one step |
| Recording, x1 | not intercepted (Canon one-shot AF) | drive lens one step |
| Recording, x5 | blocked, "Manual focus: use arrows" (avoids AF hunting / frame drops) | drive lens one step |
| x5 AF failed (no confirmation in time) | "AF failed - use arrows to focus" | drive lens one step |

- Manual drive keeps the camera in AF and lets ML move the focus motor; it needs an
  electronic lens (EF-M, STM).
- Nothing is intercepted in photo mode or with the ML menu open.

## 4. Structure

### 4.1 Files

- `modules/af_eosm/eosm_af.c` — key handling, AF task, menu
- `modules/af_eosm/eosm_af_decide.c/.h` — decision function (no ML headers, builds on the host too)
- `modules/af_eosm/test_decide.c` — host test for the decision function
- `docker/Dockerfile`, `docker/build-eosm.sh` — build environment (this tree needs
  python2, make <= 4.2 and gcc < 10, so it builds in Docker `ubuntu:20.04`)
- `modules/Makefile.modules.default` — `af_eosm` added to `ML_MODULES`

crop_rec is not modified. The core focus fixes (section 7) are applied in `src/`.

### 4.2 Units

1. **Decision** `eosm_af_decide_halfshutter()` / `eosm_af_can_drive()` — the table
   in section 3 as pure functions: `PASS`, `X1_THEN_AF` or `BLOCK_MANUAL`.
2. **Key callback** (`CBR_KEYPRESS`)
   - Half-shutter: `X1_THEN_AF` blocks the event and starts the AF task; `BLOCK_MANUAL`
     blocks and shows the hint; `PASS` lets it through. While the AF task runs, its
     own half-press is passed through.
   - Selected arrows: if the lens can be driven, `lens_focus_enqueue_step(±1)` and block.
3. **AF task**: `set_lv_zoom(1)` → stop if recording started → `SW1(1,0)` → poll
   `PROP_LV_AF_RESULT` (0 = focused) every 20 ms up to the timeout → `SW1(0,0)` → hint on
   failure → without crop_rec, restore the previous zoom.
4. **Menu** (Focus → "EOS M AF"): ON/OFF; Manual focus keys OFF / Left-Right / Up-Down
   (default Left-Right); AF in crop (x1 switch) (default ON); AF timeout 0.5-3.0 s
   (default 3.0 s); Steps per press 1-20 (default 1). Warnings for MF and Movie Servo AF.

### 4.3 Core functions used

`lens_focus_enqueue_step`, `PROP_LV_AF_RESULT` (`FOCUS_CONFIRMATION` only works outside LiveView),
`is_manual_focus`, `is_continuous_af`, `set_lv_zoom`, `SW1`, and
`crop_rec_is_enabled` as a weak symbol (0 when crop_rec is not loaded).

## 5. Error handling

- Recording starts during the AF task: release half-shutter, no zoom restore.
- Lens drive failures (soft limit, no confirmation): reported by the core.
- crop_rec not loaded: weak symbol keeps the module loadable.
- Known limitation: with mlv_lite "Rec trigger = Half-shutter" plus pre-record, the
  module blocks the half-press in x5; don't combine them (menu help says so).

## 6. Verification

- Host: `test_decide.c` covers every row of section 3 (passes).
- Build: `bash docker/build-eosm.sh` produces the EOS M zip with `ML/modules/af_eosm.mo`.
- Camera (see `modules/af_eosm/TESTING.rst`): frame drops while driving the lens
  during RAW recording; x1 → AF → x5 round trip; AF result received.
- Open risk: crop_rec polling may switch back to x5 before AF locks. If so, crop_rec
  needs a hook to pause while the AF task runs.

## 7. Core focus fixes in this branch (`src/focus.c`, `src/lens.c`)

- `lens_focus()` tells the user why it does not move the lens (MF / continuous AF).
- Skipped steps (picture being taken) and unconfirmed steps are reported as failures
  instead of being counted as moved; sending stops after a timeout or soft limit.
- Focus stacking counts the steps that really moved, reverses the partial move and
  restores the drive mode on a pre-focus failure, and its waits can be cancelled with MENU.
- Rack focus stores the end point from the steps actually moved.
- The wheel / enqueue focus queue is signed (opposite clicks cancel) and cleared on stop.

## 8. Out of scope

- Continuous AF while recording
- Touch AF position, face tracking
- Fixing crop_rec preview registers so AF is accurate in x5
