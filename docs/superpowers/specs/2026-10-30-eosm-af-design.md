# af_eosm - half-shutter AF for EOS M RAW video (design)

- Target: Canon EOS M (2.0.2), based on `dannephoto/magiclantern_hg_02` (commit `7a401f7`)
- Status: works on camera with a 15-45 STM; see `modules/af_eosm/TESTING.rst` for what was checked

The first design (2026-10-30) also planned a manual focus drive with buttons and an x1
switch for AF. Camera tests ruled both out; this document describes what is left.

## Behaviour

| Situation | Half-shutter |
|---|---|
| Camera in MF, servo AF on, photo mode, ML menu open | not intercepted |
| Before recording | Canon AF runs; "AF OK" / "AF failed" is shown |
| Recording in x1 | Canon AF runs |
| Recording in x5, AF while recording = OFF (default) | blocked, with a hint |
| Recording in x5, AF while recording = ON | Canon AF runs |

The decision is a pure function (`eosm_af_decide.c`) with a host test (`test_decide.c`).
The AF result comes from `PROP_LV_AF_RESULT`; `FOCUS_CONFIRMATION` only works outside LiveView.

## What AF needs while recording

`eosm_af_rec_active()` is exported by af_eosm and called through weak symbols (0 when the
module is not loaded):

- mlv_lite treats Small hacks as OFF for the clip. The higher levels suspend Canon LiveView
  tasks that AF needs. The level is latched at the start, so undoing always matches.
- crop_rec uses the EVF brightening method. At 10-12 bit, negative analog gain is applied
  only while recording, and the AeWb method leaves the AF data underexposed.

## Findings about the EOS M

- Left (AE lock) sends the half-shutter code 0x50 and reports the shutter as held. Right
  sends only the generic code 0x54. The dial gave no reaction in LiveView.
- The x1 switch has no effect with crop_rec presets (zoom stays 5).
- `PROP_LV_LENS`: the focus position is at offset 0x20 (0x22 is constant).
- The lens can't be driven by ML. Canon code turns PROP_LV_LENS_DRIVE_REMOTE into
  PROP_LV_FOCUS { 1, step_hi, step_lo, 0xFF, 0xFF } with steps of 1..3. Sending that property
  directly with steps up to 256 is acknowledged, but the lens doesn't move.

## Core focus fixes in this branch (`src/focus.c`, `src/lens.c`)

Failed or skipped focus steps are no longer counted as moved, focus stacking restores the
position and drive mode, its waits can be cancelled, and rack focus keeps its end point.
They only matter for lenses that ML can drive.
