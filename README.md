# Smalltalk-80

A Smalltalk-80 virtual machine, written from the Blue Book, that runs the
original Xerox Version 2 virtual image (1983) unchanged, with its display,
mouse and keyboard, the sources and changes files, and snapshots.

It runs on two machines from one set of library code:

- **The board:** the Olimex ESP32-P4-PC. HDMI display, USB keyboard and
  mouse, the image on the microSD card.
- **The PC:** the same code in an SDL3 window, with
  `source/runtime/storage` standing in for the SD card.

On the board it runs the image's own benchmarks about 6 times as fast as
a Xerox Dorado, the fastest Smalltalk machine of 1983
(`documents/benchmark.md`).

## What you need

The Xerox image and sources are not in this repository. Put these in the
storage (the SD card's top directory, or `source/runtime/storage`):

- `VirtualImage`: the image.
- `Smalltalk-80.sources`: the sources, so the browsers show source.

`documents/references.md` says where they come from.

## Building and running

In `source/apps/smalltalk`:

| | |
| --- | --- |
| `make emulator` | Build the PC version. |
| `make run` | Build and run it (copies `HostFiles.st` to the storage). |
| `make compile` | Build the board version. |
| `make upload` | Build and upload it to the board (USB-C). |

With the board connected, `source/scripts/control.py install` copies
the image, the sources and `HostFiles.st` to its SD card and starts it.
`control.py -h` lists the other commands: files, typing, mouse,
screenshots, reset, and a debugger. It also sets the board's clock.

## First steps

1. **Files.** The image has no file system of its own (it expects an
   Alto's disk). In a browser's code pane, type this, select it and
   choose **do it** from the middle-button menu:

       String class compile: 'fromHostFile: aName <primitive: 158> ^nil' classified: 'host files'. (ReadWriteStream with: (String perform: #fromHostFile: with: 'HostFiles.st')) reset; fileIn

   The browsers then show method source, and changes are logged in
   `Smalltalk-80.changes`.
2. **Save.** Use **save** in the screen menu (default name `snapshot`,
   giving `snapshot.im`). From then on the VM starts from the last image
   saved.
3. **A bigger screen.** Do it: `DisplayScreen displayExtent: 1280@720`,
   then save to keep it.

The mouse buttons are left (red, select), right (yellow, the text menu)
and middle (blue, the window menu). Without a good middle button, either :

- **Shift + left** (or Alt + left) : hold it as you would the middle one.
- **Turn the wheel.** The menu opens and stays. Point at a command, then
  click left, or turn the wheel again, to choose it.

**Print Screen** opens the system menu: choose an image, save, reset.

## Documents

| | |
| --- | --- |
| `documents/usage.md` | The mouse, the size of the screen, and saving. |
| `documents/plan.md` | The plan, stage by stage, with what passed. |
| `documents/hardware.md` | The display, keyboard, mouse, clocks, files, menu. |
| `documents/primitives.md` | The primitives, including the host files (150-160). |
| `documents/vm.md`, `image-format.md` | The VM and the image file. |
| `documents/benchmark.md` | The benchmarks and the speed-ups. |
| `documents/limits.md` | What does not work, and the known problems. |
| `source/files.md` | The source tree. |
