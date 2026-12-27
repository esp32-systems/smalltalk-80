# Limits

What does not work, or works only so far, and the known problems.

## By design

- **Object memory:** 16-bit OOPs, as the image's format has. At most
  32,768 objects and 1M words (2 MB). The image uses about 18,500
  objects, which leaves room for ordinary work but not very large data.
- **Files:** the host files (HostFiles.st) are files in the storage's top
  directory only. No directories; names are 1 to 123 characters without
  `/` or `\`. The image's own Alto disk code (`AltoFile`, primitives 128
  and 135) is not supported.
- **HostFiles.st must be filed in once** (README, First steps), then
  saved. After that the original `VirtualImage` stays unchanged; a save
  before it writes over `VirtualImage`.
- **Floats** are IEEE single precision, as the image expects.
- **The display** is one bit per pixel, at most 1280 × 720, shown 1:1 and
  centred.
- **No sound**: the image has none.
- **The board has no clock of its own.** `control.py` sets it each time
  it connects; until then it counts from 1970.
- **Time zone:** the image assumes California. The VM gives it local time
  and sets its zone to none (hardware.md, Clocks).
- **The system menu's save** needs HostFiles.st: the VM asks the image to
  save itself rather than saving between bytecodes.
- **Test scripts** (`-script`) run on the PC only.

## Known problems

- **Reading a file the image is writing:** in one benchmark run,
  `control.py get` read the results file while the suite was still
  writing it, and the suite stopped partway. Reading it once the suite
  finished was fine every time. To be looked into; until then, don't
  read or write files the image has open.
- **A pause on the board:** in the first benchmark run, one test's empty
  loop was held up by about 5 seconds. It has not happened since.
  Unexplained.
- **The keyboard** is mapped to the Alto's keys through the image's own
  table. Keys with no Alto equivalent do nothing.
