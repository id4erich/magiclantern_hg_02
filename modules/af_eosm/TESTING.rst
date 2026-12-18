EOS M AF - testing on camera
============================

Not part of README.rst: that file becomes the one-page in-camera help.

Seen on an EOS M with the 15-45 STM (4.2K 1x3 preset):

- Half-shutter AF works in x5 (AF=0).
- AF while recording = ON works with Small hacks and Brighten LV method at their
  defaults (More, AeWb).
- The dial does not move the lens yet (no reaction, cause unknown).
- The x1 switch does not take effect (zoom stays 5), so it is OFF by default.
- Left (AE lock) sends the half-shutter code 50 and reports the shutter as held;
  Right sends only the generic code 54. Neither can be used as a focus key.

Still to check, with Debug keys = ON:

1. Record RAW (mlv_lite) and press Up/Down: "pos" must change, no dropped
   frames, no stop. Holding Down must still open the ML menu.
2. Manual focus keys = Dial: which codes appear when turning the dial, if any?
3. AF while recording = ON: clip length, and corrupted frames in MLV App.
