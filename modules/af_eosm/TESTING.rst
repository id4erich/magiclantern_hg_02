EOS M AF - testing on camera
============================

Not part of README.rst: that file becomes the one-page in-camera help.

Seen on an EOS M (2.0.2) with the 15-45 STM, 4.2K 1x3 preset, 12-bit:

- Release v2 (complete zip) boots, and half-shutter AF works in x5, before and
  while recording.
- AF while recording works with Small hacks and Brighten LV method at their defaults
  (More, AeWb), so the automatic override works. It also works with Small hacks = ON,
  and with both set by hand (OFF, EVF). The clip recorded with the defaults shows the
  lens refocusing while the camera is still (frames 168 to 184).
- The x1 switch does not take effect (zoom stays 5), so it is OFF by default.
- ML can't move the lens. PROP_LV_LENS_DRIVE_REMOTE (lens_focus) and PROP_LV_FOCUS
  with steps of 16, 64 and 256, both directions, trailing bytes FF FF and 07 00, are
  all acknowledged (PROP_LV_FOCUS_DONE), but the lens position stays the same.
  In the same run, Canon's AF moved it (9867 -> 9947, 64 -> 150 cm).

- Three clips recorded with release v2 (612 frames with OFF, EVF; 426 with ON, AeWb;
  386 with More, AeWb): no missing frames, every frame decodes, no tearing, bands or
  flicker found.

Still to check:

- Maximum clip length.
- Black screen after power on. Five starts were logged, two of them black: display on,
  24 fps, but average brightness below 1 after the last switch to x5 (a dark scene gives 3).
  Good starts have the same zoom changes and timing; waiting 0.4 s between them did not
  help. crop_rec now switches again when the picture is 0 for a second. With that version,
  12 more logged starts were all good, so the recovery itself has never run yet. Check with
  Boot log ON: does "black picture, switching again" bring Y back above 0? Compare the
  registers in B*.REG (black) and G*.REG (good).
