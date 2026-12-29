# Tests

The first two compare the game with the original, on this computer. They need Python 3.9, a C compiler, `original/WIZBALL.TAP`, and `WIZBALL_ROM`, the path of a 48K Spectrum ROM: the original prints with its letters. `test/original` is the machine that runs the original.

| Test | What it checks |
|---|---|
| `rules/all.sh` | the state after each pass, with the same keys and random numbers in both: every level and weapon |
| `sound/compare.py` | what can be heard in each frame: every tune, every effect, and effects over a tune |
| `next/look.py CASE` | the program on the Next: writes its state and pictures to look at. `start`, `levels` or `things`. `time` gives the time of each part of a frame |
| `next/play.py` | the rules on the Next beside the same rules on this computer, and the frames that begin too late |

The tests in `next` start the program from NextZXOS in Pinesy, without sound. They need `PINESY_HARNESS`, the folder of pinesy-harness, and `PINESY_HARNESS_IMAGES`, a folder for the copies of the SD card.
