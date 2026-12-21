# source

| | |
| --- | --- |
| `scripts/` | Python tools : `stimage.py` (image inspector), `bbcheck.py` (BitBlt reference), `control.py` (the board or runtime from the PC). |
| `smalltalk/` | Smalltalk code filed into the image : `HostFiles.st`, the host file system (hardware.md, Files). |
| `environment/` | Build files for the board (PlatformIO, ESP-IDF) and the PC (CMake, SDL3), from c65-emulator. |
| `library/` | The library, the same on both : common, display, usb, keyboard, hid, sound, storage ; the VM : objmem (object memory, image, collector), interp (interpreter, primitives, trace, clocks), bitblt, screen (showing it), input (mouse and keyboard as input words), control (commands from control.py). `include/stpc.h` includes it all. |
| `runtime/` | The PC's stand-ins for the board (SDL3) ; `storage/` is the PC's SD card (not in git). |
| `apps/smalltalk/` | The application : `make emulator`, `make run`, `make compile`, `make upload`. |
