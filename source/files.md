# source

| | |
| --- | --- |
| `scripts/` | Python tools. |
| `environment/` | Build files for the board (PlatformIO, ESP-IDF) and the PC (CMake, SDL3), from c65-emulator. |
| `library/` | The library, the same on both : common, display, usb, keyboard, hid, sound, storage ; the VM : objmem (object memory, image), interp (interpreter, primitives, trace), bitblt. `include/stpc.h` includes it all. |
| `runtime/` | The PC's stand-ins for the board (SDL3) ; `storage/` is the PC's SD card (not in git). |
| `apps/smalltalk/` | The application : `make emulator`, `make run`, `make compile`, `make upload`. |
