# The others

`common`, `display`, `hid`, `keyboard`, `storage` and `usb` are those of the other emulators. Each has a header that says what it does. There is no sound or network, as the machine has neither.

`control/src/control.c` has the commands that only this machine has too, and `source/scripts/machine.py` is their other end. `control.py` itself is the same in all of them.

`source/runtime` is the PC's stand-in for the board, with SDL3. `source/environment` builds both.

- What all the emulators share (the display, USB, storage, network and so on) is a submodule, `source/shared`, from https://github.com/esp32-systems/components. Clone with `--recurse-submodules`, or the build fetches it. A part in `source/components` is used before one that is there.
