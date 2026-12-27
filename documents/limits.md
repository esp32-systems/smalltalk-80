# What it doesn't do

## By design

- **32,768 objects, and 2MB.** The image's format has 16 bits for an object. It starts with about 18,400, which leaves room for ordinary work, but not very large data.
- **Files are those in the image's directory**, and `HostFiles.st` has to be filed in first. An Alto's disk isn't there (`AltoFile`, primitives 128 and 135).
- **Floating point has 32 bits**, as the image expects.
- **The screen is black and white**, 1280 x 720 at most, and shown dot for dot in the middle.
- **There is no sound**, as the image has none.
- **The board has no clock.** `control.py clock` tells it.
- **The time zone.** The image thinks that it is in California. The emulator gives it local time, and sets its zone to none.
- **"Save it" in the menu needs `HostFiles.st`**, as it is Smalltalk that does the saving.
- **Keys that the Alto hadn't** do nothing.

## Not explained

- **Reading a file that the image is writing.** In one run of the benchmarks, `control.py get` read the results while they were being written, and Smalltalk stopped part of the way through. Don't use a file that the image has open.
- **A pause on the board.** In the first run of the benchmarks, one test was held up for about 5 seconds. It hasn't happened since.
- **The board started again by itself**, once, when 1280 x 720 was first tried (27th December 2026, with the version before this one). It didn't when it was tried again.
