# Changes

## 1st January 2027 : version 1.4

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.3

- **On the SD card, everything but the ROMs is in `/software/smalltalk-80`**, which was `/smalltalk-80`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/smalltalk-80`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.2

- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **`control.py` can say where a system's ROMs go on the SD card**, as they are now in `/systems/roms/<project>`. This one has none, so the emulator itself hasn't changed.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.

## 27th December 2026 : version 1.0

- **The emulator's own menu, settings and debugger are those of the other emulators**, and so are `control.py` and the options for running it with no window. Scroll Lock is the debugger, and Ctrl-Escape loads the image again.
- **`VirtualImage` is never written over.** A save goes to `snapshot.im` instead, and files with that name can't be changed from Smalltalk.
- **With no image, or a bad one, it says so**, with the files that are needed. It was a red screen.
- Files go in `/smalltalk-80` on the card. Those at the top are still found. `lastimage` isn't used any more : the settings have the name.
- `getroms.py` fetches Xerox's files.
- `control.py clock` tells the board the time. It was done each time that `control.py` was used.
- Tests that need nothing of Xerox's, and GitHub builds it.
- **It doesn't stop, or restart the board, when the screen's size is changed.** The picture was written to the frame buffer through the cache, and all of it written back at once. While that was done, a processor was sometimes given the wrong memory. Now each line is built in internal RAM, and the display's DMA copies it, as in the other emulators.
- Shift and the left button, and turning the wheel, are the middle button.

## 21st and 22nd December 2026

- The first version : `plans.md`.
