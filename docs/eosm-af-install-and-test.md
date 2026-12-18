# EOS M: install and test guide (af_eosm build)

> ⚠️ Tested on one EOS M with one lens (15-45 STM): AF works in x5 before and while
> recording. ML can't move the lens (see Known limits in the README), and the
> effect on recording time and frames is not measured. Keep your working card (e.g. Danne's official build)
> untouched and use a **separate test SD card**. If anything goes wrong, just put the
> old card back.

## 0. What you need

| Item | Requirement |
|---|---|
| Camera | Canon EOS M, **firmware 2.0.2** (ML does not run on other versions) |
| Battery | **Fully charged genuine LP-E12** (never let it die during the firmware update step) |
| SD card | Fast card for RAW (e.g. SanDisk Extreme Pro), one card only for testing |
| Lens | **Electronic AF lens** (EF-M 15-45 / 18-55 / 22mm STM, ...). Manual lenses can't autofocus |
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
| Focus mode | **AF** (not MF) | AF is off in MF |
| AF method | **FlexiZone-Single** | most reliable with crop presets |
| **Movie Servo AF** | **Disable** | the module stays inactive while it is on |

### ML menu

| Where | Value |
|---|---|
| Focus → **EOS M AF** | **ON** |
| └ AF while recording | ON to use AF while recording |
| └ AF in crop (x1 switch) | OFF |
| └ AF timeout | 3.0s |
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
- Expected: (a) "Set the camera to AF"; (b) "Disable Movie Servo AF".
  Restore the settings afterwards.

**T4. ★ Half-shutter AF in an x5 crop preset, before recording**
- Steps: x5 preset, aim at a subject, hold the half-press until focus settles.
- Expected: "AF OK" and the subject in focus.

**T5. Half-shutter in x5 while recording**
- Steps (a): AF while recording = OFF, record RAW and half-press.
- Expected (a): "AF while recording is OFF", recording continues.
- Steps (b): AF while recording = ON, same again.
- Expected (b): AF runs and shows "AF OK". Small hacks and Brighten LV method are overridden
  automatically, leave them at their defaults. Report how long the clip lasts and whether
  MLV App shows corrupted frames.

**T6. AF failure handling**
- Steps: x5 preset, before recording, half-press at a plain white wall.
- Expected: "AF failed".

**T9. Module OFF**
- Steps: set EOS M AF to OFF.
- Expected: half-shutter behaves like the stock Danne build.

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
- Result of each test (pass / fail / different) and the exact on-screen messages
- Especially **T5b** (AF while recording)

Note: this build is made from Danne's February 2024 source (`7a401f7`), so it may differ
slightly from newer official Danne releases.
