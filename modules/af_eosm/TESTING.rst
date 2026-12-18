EOS M AF - testing on camera
============================

Not part of README.rst: that file becomes the one-page in-camera help.

Check in this order:

1. Record RAW (mlv_lite) and press the arrows: check for dropped frames or
   stopped recording. If it hurts recording, set Manual focus keys = OFF.
2. In a crop preset, before recording, half-press: x1 switch, AF, back to x5
   with a correct preview.
3. When AF locks, "AF failed" must not show. With Debug keys = ON, report the
   "AF task: result" value (0 = focused, -1 = no result before the timeout).
4. Press an arrow twice: the shown lens position must change between presses.
