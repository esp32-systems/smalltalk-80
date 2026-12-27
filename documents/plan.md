# Plan: Smalltalk-80 running the original Xerox image

## Goal

A Smalltalk-80 virtual machine that runs the original Xerox virtual image
(the 1983 "Version 2" distribution given to the licensees, the one described
in the Blue Book) unchanged, with its display, mouse and keyboard, and that
can save a snapshot and read the sources file.

As in `/aux/claude/c65-emulator` and `/aux/claude/eloise`, there are twin
implementations from one set of library code:

- **Board:** the Olimex ESP32-P4-PC (Rev D): HDMI display, USB keyboard and
  mouse on the hub, the image on the microSD card.
- **PC:** the same library in an SDL3 window (Linux first; Windows and macOS
  through the existing `common.*.make` files), with a directory standing in
  for the SD card.

Only the hardware abstraction layer differs. A program or image that runs on
one runs on the other unchanged.

## Rules

- **Code:** code under `/aux/claude` is ours (MIT) and may be copied. Outside
  sources (other Smalltalk-80 implementations, papers, web pages) are used as
  **reference only**: read for understanding and used to check results, never
  copied. Where an outside source settled a question, say so in a comment
  with the reference, not the code.
- **Reference material** (books, PDFs, the Xerox distribution, outside source
  trees) is kept outside the tree, in `/aux/systems/waiting/smalltalk-sources/`, as in
  `p-system-sources`. Only what the build needs (the image, the sources file)
  is copied into `source/runtime/storage`.
- **One step at a time:** nothing is downloaded, researched or built until
  the stage is agreed. Each stage ends with a check before the next starts.
- A `files.md` in every directory; the project under local git (`main`, no
  remote).

## Layout

Follows `c65-emulator`:

```
smalltalk/
  documents/        plan.md, vm.md (the VM as the image sees it), hardware.md,
                    image-format.md, primitives.md, references.md, status.md
  source/
    environment/    board/ (platformio.ini, sdkconfig.defaults), board.make,
                    emulator.make, common.*.make   <- from c65-emulator
    library/        common, display, usb, hid, keyboard, storage, control
                                                   <- from c65-emulator
                    objmem, interp, primitives, bitblt, st80io  <- new
    runtime/        the SDL3 host (PC); storage/ is the PC's "SD card"
    apps/smalltalk/ the application: Makefile with make emulator, make run,
                    make test, make upload
    scripts/        Python tools (image inspector, trace compare, control)
  tools/            tools for the reference material (OCR, shar extraction)
  build/
```

## Progress

`[x]` done, `[ ]` to do, `[~]` in progress.

## Stage 1: specification

- [x] Collect the references into `/aux/systems/waiting/smalltalk-sources/` and list
      them in `documents/references.md`:
  - the Blue Book, *Smalltalk-80: The Language and its Implementation*
    (Goldberg and Robson, 1983), Part Four: the formal specification of the
    object memory, interpreter and primitives;
  - *Smalltalk-80: Bits of History, Words of Advice* (Krasner, 1983): the
    first implementations, their speeds and their mistakes;
  - the Xerox Version 2 distribution: the virtual image, the
    `Smalltalk-80.sources` file, the documentation that came with it, and
    the bytecode trace files for checking a new interpreter, if they are in
    the copy found (Mario Wolczko's archive is the expected source);
  - outside implementations to read, for reference only (for example Dan
    Banay's C++ version and Rochus Keller's, both of which run this image).
  - check and record the image's redistribution terms.
- [x] `documents/image-format.md`: the file layout (header, object space,
      object table), word order, how object space and the object table are
      found, the header fields of each object.
- [x] `documents/vm.md`: the object pointer format (15-bit OOPs and
      SmallIntegers), the object table entry bits, the fixed objects
      (nil, true, false, the special selectors, the classes the VM knows),
      contexts, method headers and literal frames, the bytecode set.
- [x] `documents/primitives.md`: every primitive the Blue Book defines,
      and which ones the Xerox image calls outside the Blue Book (found by
      scanning its methods with the stage-3 inspector). The file and disk
      primitives in particular are not in the Blue Book and must be found
      from the image itself.
- [x] `documents/hardware.md`: what the VM provides: the display bitmap
      and its size, the cursor, the three mouse buttons (red, yellow, blue)
      and how a two- or three-button USB mouse maps to them, the keyboard
      event words the image's `InputState` decodes, the clocks, the files.
      The board's own parts are as `c65-emulator/documents/hardware.md`.

**Check:** the documents agree with the image, as read by the inspector.
**Passed (2026-12-21):** the image loads with no integrity errors; the
inspector's method names match the distribution's `method_table`; the
fixed OOPs, Float format, special selectors, primitives, keyboard map and
button numbering were all read from the image. **Stage 1 complete.**

## Stage 2: the framework (twin builds)

- [x] Copy from `c65-emulator`: `environment/`, `runtime/`, and the
      library parts `common`, `display`, `usb`, `hid`, `keyboard`, `sound`,
      `storage` (and later `control`). Remove what is C65-specific. The
      single include is `stpc.h`. (Escape still quits the PC runtime:
      changed in stage 7, as the image uses Escape.)
- [x] `apps/smalltalk`: an application that opens the display, reads the
      keyboard and mouse and lists the storage, on both the PC and the board.
      PC: screen checked with `-shot`. Board (2026-12-21): uploaded; its log
      shows the SD card listed and the USB keyboard, mouse and gamepad
      mounted, with mouse movement reported. The HDMI picture and the mouse
      confirmed working by eye (2026-12-21).
- [x] Command line on the PC: `-image <file>`, `-storage <dir>`, `-trace`,
      `-headless`, and `-shot <file> <ms>` (save the screen as a PPM, then
      stop: for tests). No `-scale`: the PC window is resizable and scales.

**Check:** `make emulator` and `make upload` both build; the same test
picture and the same input echo appear on the PC and on HDMI.
**Passed (2026-12-21). Stage 2 complete.**

## Stage 3: object memory and image loader

- [x] `objmem`: object space and object table in memory, with accessors
      (fetch and store pointer, word and byte; class; size; the OT bits).
      On the board the object space is in PSRAM; the object table (64K
      words) may go in on-chip SRAM for speed (decided in stage 9 from
      measurements).
- [x] Image loader: read the file from storage, fix the word order, build
      the table.
- [x] Integrity check on load: every live OT entry points into object space,
      every class pointer is a class, every pointer field is a SmallInteger
      or a live OOP.
- [x] `scripts/stimage.py`, a Python image inspector, written from the
      documents: lists classes, their method dictionaries and
      disassembled methods, finds every primitive number used, prints an
      object. Used to confirm the stage-1 documents and to debug later.

**Check:** the image loads and passes the integrity check in both builds;
the inspector and the C loader agree on object counts and a sample of
objects.
**PC: passed (2026-12-21):** 18,391 objects, 0 errors, checksum 92D66263 in
both the C loader and `stimage.py checksum` (every object's OOP, size,
class and fields). Board: runs, but `VirtualImage` is not yet on its SD
card.

## Stage 4: the interpreter

- [x] Fetch and dispatch of all the bytecodes: stack, push and store, jump,
      send (including the special selectors), return.
- [x] Contexts: method and block contexts, the active context and its
      cached registers (IP, SP, method, receiver, home).
- [x] Message lookup through the class hierarchy, `doesNotUnderstand:`, and
      a method cache.
- [x] Primitives, in groups: SmallInteger arithmetic; Float; LargeInteger
      (only if the image calls them; otherwise its Smalltalk fallback code
      runs); subscript and stream; storage management (`new`, `become:`,
      `instVarAt:`, `asOop`, `someInstance`/`nextInstance`); control
      (`perform:`, `value`, `blockCopy:`); processes and semaphores (signal,
      wait, resume, suspend, the asynchronous signals); system
      (`==`, `class`, `quit`, `snapshot`).
- [x] Process switching and the pending-semaphore queue, checked between
      bytecodes.
- [x] Trace output: bytecode, receiver class, selector, depth (`-trace`), in
      the same form as the Xerox trace files where those exist.

**Check:** the first N bytecodes, with their sends and results, match the
Xerox trace files (`scripts/tracecmp.py`). Without them: the image runs
its start-up, and a headless run evaluates simple expressions.
**Passed (2026-12-21):** `-trace 1982` matches all 615 lines of trace 3
(sends, primitives, returns, indentation), and `-trace2 499` all 609 lines
of trace 2 with every bytecode number. (Compared with `diff`; no
`tracecmp.py` was needed.) Untraced, the image runs 147,592 bytecodes and
stops when the object table is full: stage 5. Not implemented, by choice:
LargeInteger primitives 21-37 and the optional 103-105 (the image's own
code runs instead), snapshot 97 (stage 8), BitBlt 96 (does nothing until
stage 6). Found on the way: the Xerox VM's `@` primitive fails unless both
values are 0-8191 (the book's code tests the OOPs); copied, and commented,
so the traces match. **Stage 4 complete.**

## Stage 5: memory management

The Blue Book describes reference counting plus a mark-sweep collector for
cycles. A mark-sweep collector with compaction (moving objects is cheap,
because everything goes through the object table) is simpler and is the
proposed choice; reference counting is not implemented unless the
measurements in stage 9 call for it.

- [x] Allocation from free space, and free OT entries.
- [x] Mark from the roots (the special objects, the active context, the
      process scheduler), sweep, compact.
- [x] `become:` and the instance enumeration primitives against the
      collector. (`become:` swaps object table entries; enumeration is in
      OOP order: neither depends on where objects are in object space.)

**Check:** a headless run that allocates heavily (a loop building
collections) runs for minutes with a stable free space, and the integrity
check passes after every collection in a debug build.
**Passed (2026-12-21):** `-headless -gccheck` for two minutes: 3.3 billion
bytecodes, 41,278 collections, the integrity check after every one with no
errors, object space between 277K and 460K words used. The collector runs
between bytecodes when fewer than 128K words or 2,048 OOPs are free; it
marks contexts only up to their stack pointer and sets the slots above to
nil. (The image is idling: nothing is drawn yet.) **Stage 5 complete.**

## Stage 6: display, BitBlt and the cursor

- [x] BitBlt (`copyBits`): all sixteen combination rules, the halftone,
      clipping, overlap in either direction; and `drawLoopX:Y:` if the
      image uses it as a primitive.
- [x] `beDisplay`: the display bitmap is the image's `DisplayScreen`. It is
      copied to the frame buffer, only the changed rectangles, each frame.
- [x] `beCursor`: the 16×16 cursor drawn over it, and the cursor position.
- [x] The display size: the image's own size first (expected 640×480; to
      be confirmed in stage 1), placed on the 1280×720 HDMI output either
      1:1 centred or scaled. A larger Smalltalk screen (e.g. 1280×720 or
      640×360 at 2×) is an option once the original size works.

**Check:** the image's screen appears identically on the PC and the board;
a set of BitBlt cases (`scripts/bitblt-tests`) gives the same bits as a
simple reference written in Python from the Blue Book's specification.

**Passed on the PC (2026-12-21):** the image's screen (System Transcript,
System Workspace, browser, the arrow cursor) is drawn 640×480, 1:1, centred.
`-bbtest 20000` against `scripts/bbcheck.py` (a pixel-by-pixel reference
from the book's definition): 20,000 random cases, all sixteen rules,
halftones, clipping, a third of them within one form (overlap), no
errors. `drawLoopX:Y:` (primitive 104) is used by the image but optional:
it fails and the image's own code draws the line (stage 9 may add it).
The board: waits for `VirtualImage` on its SD card.

## Stage 7: input and time

- [x] Mouse: position, the three buttons as red/yellow/blue, sampling and
      `cursorLink:`.
- [x] Keyboard: PC key codes to the event words the image's `InputState`
      expects (the Xerox keyboard), with the keys that have no PC equivalent
      (for example the left arrow for assignment and the up arrow for return)
      on spare keys, documented in `hardware.md`.
- [x] The input event queue and the input semaphore.
- [x] Clocks: `secondClock` (seconds since 1 January 1901),
      `millisecondClock`, and `signal:atMilliseconds:` for `Delay`.
- [x] Idle: when only the idle process runs, sleep until the next event or
      timer, so the PC is not busy and the board can do other work.

**Check:** the image is usable: windows can be opened, moved and closed;
a browser shows code; text can be typed and a `printIt` works.

**Passed on the PC (2026-12-21):** with `-script` (scripts of pointer
moves, button presses, typing and screenshots; `apps/smalltalk/script.c`):
a browser opened from the screen menu, framed, browsed to `Integer>>even`
(decompiled: no sources until stage 8); a window closed from the blue menu;
typing, with `_` as ← and `^` as ↑; `3 + 4` printIt gives 7;
`(Delay forSeconds: 2) wait. Time now printString , ' ' , Date today
printString` gives the host's local time and date. The image applies a
time zone of its own (Pacific); the VM sets it to none at start-up
(hardware.md, Clocks). Idle: the image's controllers poll the mouse, so a
slice of bytecodes that polled it, drew nothing and left no input unread is
idle; after three, the VM sleeps until the next frame or timer: 99% idle
with nothing happening. The runtime no longer quits on Escape. The board
waits for `VirtualImage` on its SD card. **Stage 7 complete.**

## Stage 8: files and snapshot

- [x] A file system for the image: it has none of its own (stage 1 found
      only the Alto disk primitives). Proposed: file classes and primitives
      of our own, on the storage library (a directory on the PC, FAT on the
      SD card), filed in once and kept by a snapshot (primitives.md, Files).
      Done: `source/smalltalk/HostFiles.st` (HostFile, HostFilePage,
      HostFileDirectory) on primitives 150-159, filed in with a one-line
      doIt (hardware.md, Files); it sets `Disk` and `SourceFiles`. Passed:
      the browser shows `Integer>>even` from Smalltalk-80.sources.
- [x] The sources and changes files, so the browser shows method source
      and edits are recorded.
      Passed: method source from Smalltalk-80.sources in the browser;
      `Integer compile: 'answerTest ^42' classified: 'testing'` is logged
      to Smalltalk-80.changes with the snapshot marker.
- [x] `snapshot`: write the image back to storage, in the original format,
      and restart from it.
      Passed: `Smalltalk saveAs: 'snapshot' thenQuit: false` writes
      snapshot.im (and `lastimage`, which names the image to start from);
      started again with no `-image`, it resumes where it was saved and
      `3 answerTest` gives 42. `stimage.py check` reads it with no errors
      and the same checksum as the C loader.

**Check:** browse a method's source; change a method, snapshot, quit,
reload, and the change is there; the saved image also loads in the other
build.

**Passed on the PC (2026-12-21)**, as the items say. On the board (2026-12-21):
the PC's snapshot.im (with HostFiles and a snapshot in its Transcript),
copied with `control.py put`, loads and runs, as `lastimage` names it.

## Stage 9: the board, and speed

- [x] Run the application on the ESP32-P4-PC with the image on the SD card.
      The interpreter on one core; USB on the other, as in `c65-emulator`.
      Passed (2026-12-21): installed with `control.py install`, the image
      started and drew its screen (seen by `control.py shot`, and confirmed
      on the HDMI screen); about 1.4 million bytecodes in 5 seconds while
      66% idle (a first figure, not a benchmark).
- [x] Measure with the image's own benchmarks (the "Bits of History"
      macro and micro benchmarks, if they are in the image) on both builds;
      compare with the published figures for the Dorado and the other 1983
      machines.
      Done (2026-12-21): documents/benchmark.md. The board is 2.7× a Dorado
      on the macro tests (geometric mean), the PC 79×.
- [x] Speed-ups as the measurements show the need: the method cache size;
      the object table in on-chip SRAM; the display copy moved to the second
      core; a faster dispatch (computed goto, where the compiler allows it).
      Done (2026-12-21), documents/benchmark.md: method contexts reused,
      collections without compaction, the screen drawn on core 1, a
      256 KB L2 cache. The board went from 2.7× to 6.1× a Dorado.

**Check:** the board runs the image at a usable speed, with the same
results as the PC.

## Stage 10: tools and finishing

- [x] `control.py` (from `c65-emulator`): files on the SD card, type into
      the image, screenshot, reset, through the USB-C port or the PC's TCP
      port.
      Passed (2026-12-21): `ls`, `get`, `put`, `type`, `shot`, `status`,
      `reset`, and `install` (the image and sources, then reload) on the
      runtime (`-control`) and the board; the board's first screenshot
      showed the image running.
- [x] A VM debugger: stop, show the active context, the stack, the
      process list; step a bytecode.
      Passed (2026-12-21, runtime): `control.py pause`, `context` (the
      context chain, each with its method, IP, SP and receiver, the first
      with its stack), `processes`, `step [n]`, `resume`
      (library/interp/src/debug.c). On the board too (2026-12-21).
- [x] A system menu (as the C65's disk menu): choose an image, reset,
      snapshot.
      Passed (2026-12-21, PC): Print Screen opens it, drawn in the image's
      own font; Return starts the chosen image (and it is the start image
      from then on), R reloads the running one, S has the image save
      itself (Smalltalk's own save, through HostFiles.st's SaveRequests
      process and primitive 160) and the saved image reloads and responds
      (apps/smalltalk/menu.c). On the board, it opens and closes
      (`control.py key`).
- [x] A larger Smalltalk screen (`DisplayScreen displayExtent:`), e.g.
      1280 × 720 at 1:1 on the board.
      Passed (2026-12-21, PC): `DisplayScreen displayExtent: 1280@720`
      (do it) fills the screen at 1:1, the windows redraw, and the mouse
      and menus work across it. Any size up to 1280 × 720
      works (it is centred). On the board too (2026-12-21), done through
      `control.py mouse`, `type` and `shot`.
- [x] `README.md` and `documents/limits.md`: what works and what does not.
      Done (2026-12-21).

## Testing

- **Image integrity** after load, after every collection (debug build),
  and after a snapshot.
- **Trace comparison** against the Xerox trace files: the strongest single
  test of the interpreter, if the files are available.
- **Headless tests** (`make test`): the PC build runs the image without a
  window, types expressions in through the input queue, and reads results
  back (from the transcript or the display as text, decided in stage 4),
  compared with expected output.
- **BitBlt tests** against a Python reference.
- **Twin check:** every test that can runs on both builds and gives the same
  answer.

## Open questions

- On HDMI: 1:1 centred, or ×1.5 to fill the height? (hardware.md, Display)
Settled:

- Mouse (stage 7): left red, right yellow, middle blue; Alt or Shift + left
  is blue too, and so is turning the wheel, which holds it (hardware.md,
  Mouse).
- Files (stage 8): classes and primitives of our own, `HostFiles.st` on
  primitives 150-159 (primitives.md, Files).

- The screen (2026-12-21): 640 × 480 first; enlarge it later, once the
  original size works (an item in stage 10).

- The image: Wolczko's copy of the Xerox Version 2 tape. Traces 2 and 3
  are with it; trace 1 is not.
- The image has no usable file system: only Alto disk primitives (128, 135).
- Floats are IEEE single precision, high word first.

## Risks

- **Undocumented primitives** in the Xerox image (files, possibly others):
  mitigated by scanning the image for every primitive number in stage 1
  and reading what the methods expect when a primitive fails.
- **Interpreter bugs** that show only deep into start-up: the trace files,
  the integrity check and the inspector.
- **Speed on the board:** PSRAM latency on every object access. Measured
  early (stage 3 can time a walk of the whole image) so the layout can be
  chosen before the interpreter is built around it.
- **Keyboard mapping:** the Xerox keyboard's codes and special characters;
  resolved from the image's `InputState` code.
