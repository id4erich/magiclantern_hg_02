# EOS M: install and test guide (af_eosm build)

> ⚠️ This build has been compiled and its decision logic tested on a PC, but it has
> **never been run on a camera**. Keep your working card (e.g. Danne's official build)
> untouched and use a **separate test SD card**. If anything goes wrong, just put the
> old card back.

## 0. What you need

| Item | Requirement |
|---|---|
| Camera | Canon EOS M, **firmware 2.0.2** (ML does not run on other versions) |
| Battery | **Fully charged genuine LP-E12** (never let it die during the firmware update step) |
| SD card | Fast card for RAW (e.g. SanDisk Extreme Pro), one card only for testing |
| Lens | **Electronic AF lens** (EF-M 15-45 / 18-55 / 22mm STM, ...). Manual lenses can't test AF or lens drive |
| Build | `platform/EOSM.202/magiclantern-crop_mood.*.EOSM202.zip` (build with `bash docker/build-eosm.sh`) |

**Check the firmware:** mode dial on Photo (middle) → MENU → wrench tab → **Firmware Ver.**
If the entry is missing: Auto mode → INFO → CA → choose M → reboot, then look again.
If it is not 2.0.2, update with Canon's official 2.0.2 firmware first.

**The zip contains:** `autoexec.bin`, `ML-SETUP.FIR`, `ML/` (with `modules/af_eosm.mo`,
`crop_rec.mo`, `mlv_lite.mo`, `sd_uhs.mo`, ...).

## 1. Install

### A. First Magic Lantern install on this camera

1. **Format the card**: on the computer as FAT32 or exFAT (on a Mac use MS-DOS/FAT32),
   then once more in the camera with Canon's **Format card**.
2. **Copy files**: copy the zip contents (`autoexec.bin`, `ML-SETUP.FIR`, `ML`) to the
   **root of the card**, next to `DCIM` and `MISC`.
3. **Set the boot flag**: card in the camera, mode dial on **Photo** → MENU → wrench tab →
   **Firmware Ver. 2.0.2** → choose **Camera** (not Lens) → OK.
4. When the green "SUCCESS" / restart screen appears, turn the camera off.

### B. Already running a Danne build (boot flag already set)

1. Keep your current card as a backup.
2. **Format the test card in the camera.**
3. Copy `autoexec.bin` and the `ML` folder from the zip to the root of the card.

No firmware update step is needed. Starting from a freshly formatted card avoids mixing
old settings from `ML/SETTINGS`.

## 2. First boot and modules

1. Mode dial on **Movie**, power on.
2. **Open the ML menu**: press and hold the trash button, or tap the screen with two
   fingers. Inside the ML menu, MENU means "back".
3. **Modules** tab: enable `crop_rec`, `mlv_lite`, `mlv_play`, `sd_uhs` and **`af_eosm`**
   (`mlv_snd` if you need sound).
4. **Power off and on again** — modules load at boot.
5. Success: the **Focus** tab shows **"EOS M AF"**.
6. (Optional) Debug → SD Overclock 192 or 240 MHz, then reboot.

## 3. Settings before testing

### Canon menu

| Setting | Value | Why |
|---|---|---|
| Focus mode | **AF** (not MF) | ML can't move the lens in MF |
| AF method | **FlexiZone-Single** | most reliable with crop presets |
| **Movie Servo AF** | **Disable** | ML lens drive is refused while it is on |
| Continuous AF (photo menu) | Disable | needed for the focus stacking test |

### ML menu

| Where | Value |
|---|---|
| Focus → **EOS M AF** | **ON** |
| └ Manual focus keys | Left/Right |
| └ AF in crop (x1 switch) | ON |
| └ Steps per press | 5-10 for testing (one step may be too small to see) |
| └ AF timeout | 3.0s |
| Focus → Focus Settings → Step Size | 1-2 (start small with STM lenses) |
| Focus → Focus Settings → Step Wait | ON |
| crop_rec → Customize buttons → **Half-Shutter** | **OFF** (Danne's default "Focus aid" mixes with this module's half-press) |
| mlv_lite → Rec trigger | OFF (half-shutter trigger can't be combined with this module) |

## 4. Tests

Record each test as **pass / fail / different**. Screen recordings of failures help a lot.

**T0. Basics**
- Steps: boot → LiveView → open/close the ML menu → one photo and a few seconds of video.
- Expected: same as the stock Danne build.

**T1. Menu warnings**
- Steps: (a) set Canon focus mode to MF and look at Focus → EOS M AF; (b) back to AF,
  enable Movie Servo AF and look again.
- Expected: (a) "Set lens/camera to AF for ML focus drive"; (b) "Disable Movie Servo AF".
  Restore the settings afterwards.

**T2. Arrow lens drive (before recording, crop preset OFF)**
- Steps: turn crop_rec presets off; press ◀ and ▶ once each, then several times.
- Expected: one focus step per press, ◀ and ▶ move in opposite directions; quick ◀▶
  presses cancel out.
- On failure, note any on-screen message ("Focus: ...").

**T3. ★ Arrow lens drive while recording (most important)**
- Steps: 1080p (3x3) preset, record RAW for 30 s, press ◀▶ 5-10 times while recording.
  Repeat with an x5 preset (e.g. 2.5K).
- Expected: recording does not stop, the indicator never turns red (dropped frames),
  and the clip plays in MLV App without dropped or corrupted frames.
- If it fails: use the module with Manual focus keys = OFF, and report which preset failed.

**T4. ★ Half-shutter AF in an x5 crop preset, before recording**
- Steps: x5 preset, aim at a subject, short half-press.
- Expected: view switches to wide x1 → AF runs → back to x5, in focus.
- Watch: how long x1 stays, and whether the x5 preview is fine afterwards (black or
  garbled). A black screen usually comes back with another half-press.
- "AF failed" every time: x1 may be switched back to x5 too early, or no AF result
  arrives. Please report it — crop_rec may need a "wait while AF" hook.
- View never switches to x1: the module didn't get the half-press; check the crop_rec
  Half-Shutter setting.

**T5. Half-shutter in x5 while recording**
- Steps: record RAW in an x5 preset and half-press.
- Expected: "Manual focus: use arrows", no AF hunting, recording continues.

**T6. AF failure handling**
- Steps: x5 preset, before recording, half-press at a plain white wall.
- Expected: within 3 s "AF failed - use arrows to focus", back to x5.
  A shorter AF timeout shortens the wait when Canon reports no result.

**T7. Rack focus round trip (core fix)**
- Steps: in the Focus menu set the rack focus end point with the arrows (e.g. +10 steps),
  then run rack focus 5+ times.
- Expected: the lens goes back and forth between the same two points; it does not drift.

**T8. Focus stacking (core fix, photo mode)**
- Steps: (a) run a stack with 1 in front / 1 behind; (b) run again and press MENU midway;
  (c) enable continuous AF and run.
- Expected: (a) 3 pictures, lens back at the start, "Focus stack done!"; (b) stops, lens
  returns, drive mode (self-timer etc.) restored; (c) "Please disable continuous AF", and
  MENU gets you out.

**T9. Module OFF**
- Steps: set EOS M AF to OFF.
- Expected: half-shutter and arrows behave like the stock Danne build.

## 5. If something goes wrong

- **Freeze**: pull the battery and power on again.
- **Shutter won't release / LiveView hangs**: possibly the known EOS M "shutter bug".
  Twist the lens slightly off and back on, or power off and on again within 1-2 s.
- **Go back**: put your backup card in; the camera boots the previous build.
- **Uninstall ML completely**: Photo mode → Firmware Ver. → Camera → follow the screen to
  clear the boot flag → format the card.

## 6. Reporting results

Please include:

- Lens model
- Crop preset name and bit depth (10/12/14-bit)
- Result of T0-T9 (pass / fail / different) and the exact on-screen messages
- Especially **T3** (dropped frames while recording) and **T4** (how long x1 stays, AF success)

Note: this build is made from Danne's February 2024 source (`7a401f7`), so it may differ
slightly from newer official Danne releases.
