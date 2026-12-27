# Primitives

Every primitive number used by a method in the Xerox image, from
`source/scripts/stimage.py IMAGE primitives`. The definitions are the Blue
Book's: chapter 29, code in `blue-book-src/VMsrc/Interpreter/`, and prose
for the I/O primitives (pages 647-653).

A primitive that fails leaves the stack unchanged, and the method's own
bytecodes run. **Optional** below means the image's method has Smalltalk
code that does the same job when the primitive fails, so a VM can leave it
out (and add it later for speed). The Blue Book's own interpreter fails all
the LargeInteger primitives.

| No. | Used by | Notes |
| --- | --- | --- |
| 1-18 | SmallInteger `+ - < > <= >= = ~= * / \\ // quo: bitAnd: bitOr: bitXor: bitShift:`, Number `@` | Fail if an argument is not a SmallInteger or the result does not fit. `/` fails unless exact. 7 and 9 are also used by `Object>>tryPrimitive...` (the debugger's way of running a primitive). |
| 21-37 | LargePositiveInteger, the same selectors as 1-17 | **Optional.** |
| 40-54 | `SmallInteger>>asFloat`, Float `+ - < > <= >= = ~= * /`, `truncated`, `fractionPart`, `exponent`, `timesTwoPower:` | Floats are IEEE single (vm.md). `truncated` fails if the result is not a SmallInteger. |
| 60, 61 | `at:`, `at:put:`, `basicAt:`, `basicAt:put:`, LargeInteger `digitAt:`, `digitAt:put:` | Indexable fields after the fixed ones; bytes, words or pointers, by the class's instance specification. Words answer `positive16BitIntegerFor:`. |
| 62 | `size`, `basicSize`, `digitLength` | Number of indexable fields. |
| 63, 64 | String `at:`, `at:put:` | Characters from the character table. 64 is also `Object>>tryPrimitive2:with:`. |
| 65-67 | ReadStream `next`, WriteStream `nextPut:`, PositionableStream `atEnd` | Fast paths for streams over Arrays and Strings; fail otherwise. |
| 68, 69 | CompiledMethod `objectAt:`, `objectAt:put:` | The header and literals. |
| 70, 71 | `basicNew`, `new`, `basicNew:`, `new:` | |
| 72 | `become:` | Swaps the two objects' OT entries. |
| 73, 74 | `instVarAt:`, `instVarAt:put:` | |
| 75, 76 | `asOop`, `hash`, `Symbol>>hash`; `asObject` | asOop is the OOP / 2 (a SmallInteger); asObject the reverse, failing for a free entry. |
| 77, 78 | `someInstance`, `nextInstance` | In OOP order. |
| 79 | `CompiledMethod class>>newMethod:header:` | |
| 80 | `blockCopy:` | vm.md. |
| 81, 82 | BlockContext `value...`, `valueWithArguments:` | |
| 83, 84 | `perform:...`, `perform:withArguments:` | |
| 85-88 | Semaphore `signal`, `wait`, Process `resume`, `suspend` | vm.md, Processes. |
| 89 | `flushCache` | Empty the method cache. |
| 90 | `primMousePt` | A new Point: the mouse position. |
| 91 | `primCursorLocPut:`, `primCursorLocPutAgain:` | Move the cursor (and the mouse position, if linked). |
| 92 | `Cursor class>>cursorLink:` | true: the cursor follows the mouse. |
| 93 | `primInputSemaphore:` | The semaphore to signal for each input word. |
| 94 | `primSampleInterval:` | Minimum milliseconds between mouse movement events. |
| 95 | `primInputWord` | The next input word (below). |
| 96 | BitBlt `copyBits`, `copyBitsAgain` | Blue Book chapter 18; code in `VMsrc/BitBlt`. |
| 97 | `snapshotPrimitive` | Write the image (image-format.md). The active context must be stored in the active Process first. |
| 98 | `Time class>>secondClockInto:` | Seconds since midnight before 1 January 1901, unsigned 32 bits, into the first four bytes of the argument. The argument is a 4-byte LargePositiveInteger (`Time class>>millisecondClockValue` makes one), so the bytes are **least significant first**. |
| 99 | `Time class>>millisecondClockInto:` | The millisecond clock, unsigned 32 bits, likewise. |
| 100 | `signal:atMilliseconds:` | Signal the semaphore when the millisecond clock reaches the 4-byte value (least significant byte first, as 99) (at once if it has passed). Only the last one is remembered; a non-Semaphore cancels it. |
| 101 | `Cursor>>beCursor` | The 16×16 cursor, ORed onto the screen. |
| 102 | `DisplayScreen>>beDisplay` | The screen's bitmap. |
| 103 | `CharacterScanner>>scanCharactersFrom:to:in:rightX:stopConditions:displaying:` | **Optional** (text display speed). |
| 104 | `BitBlt>>drawLoopX:Y:` | **Optional** (line drawing speed). |
| 105 | String / ByteArray `primReplaceFrom:to:with:startingAt:`, `replaceFrom:to:withString:startingAt:`, `Object>>tryPrimitive4:...` | **Optional** (copying). |
| 110, 111 | `==`, `Character>>=`; `class` | |
| 112 | `coreLeft` | Free words in object space. |
| 113 | `quitPrimitive` | Exit the VM (on the board: return to the system menu). |
| 114 | `exitToDebugger` | The VM debugger (stage 10); until then, stop with a message. |
| 115 | `oopsLeft` | Free OT entries. |
| 116 | `signal:atOopsLeft:wordsLeft:` | The low space semaphore and its two limits. |
| 128 | `AltoFile>>dskprim:address:command:page:semaphore:` | **Not implemented.** The Alto's raw disk. When it fails, the method sets the file's error field to -1 and returns. See Files, below. |
| 135 | `AltoFile>>beSnapshotSerialNumber:leaderVirtualDiskAddr:` | **Not implemented**, likewise Alto-only. |

## Input words (primitive 95)

A buffered stream of 16-bit words, the input semaphore signalled once for
each word. The type is the top four bits, the parameter the low twelve:

| Type | Meaning |
| --- | --- |
| 0 | Delta time: milliseconds since the last event (if it fits in 12 bits) |
| 1 | Mouse X |
| 2 | Mouse Y |
| 3 | Bi-state device down (parameter: which, below) |
| 4 | Bi-state device up |
| 5 | Absolute time: the next two words are the 32-bit millisecond clock |

Each event is a time word (type 0, or 5 and two more words), then one or
more words of types 1-4.

Bi-state device numbers (the low eight bits of types 3 and 4):

| Number | Device |
| --- | --- |
| ASCII | A key on an **undecoded** keyboard: the unshifted character on the key (the "A" key gives `a`, the "2" key gives `2`); backspace 8, tab 9, line feed 10, return 13, escape 27, space 32, delete 127 |
| 130 | "Red" button (the book's table says 128 : swapped in the errata ; hardware.md) |
| 129 | "Yellow" button |
| 128 | "Blue" button (the book says 130) |
| 131-135 | The five keyset paddles, right to left |
| 136 | Left shift (undecoded keyboard) |
| 137 | Right shift |
| 138 | Control |
| 139 | Alpha lock |

On a **decoded** keyboard the parameter is the full shifted and controlled
ASCII, with a down and an up word for each keystroke. Which kind the
Xerox image expects, and how it maps the Alto's special keys (the left
arrow for assignment, the up arrow for return), is read from its
`InputState` code in stage 1's hardware.md.

## Files

Primitives 128 and 135 are the only file access in the image, and they
drive an Alto's disk directly. So, as Wolczko found, the unmodified image
has no usable file system on any other machine: the browsers decompile
methods rather than reading `Smalltalk-80.sources`. The image starts and
runs without them.

Stage 8 therefore has to add a file system. The choices:

1. **A new FileDirectory/File subclass and primitives of our own** (an
   unused range, e.g. 150-159) for a host file, filed in on first boot and
   saved by a snapshot. The image is changed only by adding classes, and
   the original stays loadable.
2. **Emulate the Alto disk behind primitive 128**, with a disk image file:
   the image's own AltoFile code then works unchanged, but only on an
   Alto-format disk, which then has to be built and filled from the host.

Option 1 was chosen (stage 8): `source/image/HostFiles.st` adds
HostFile, HostFilePage and HostFileDirectory on these primitives
(`source/components/interp/src/files.c`). A file is a host file, by name, in the
image's own directory (no others), read and written in 512-byte
pages, page n at byte (n − 1) × 512.

| No. | Method | Does |
| --- | --- | --- |
| 150 | `HostFileDirectory>>primNameAt: n` | The n'th file's name (files only, from 1), or nil |
| 151 | `HostFile>>primSize: name` | The file's size in bytes, or nil if there is none |
| 152 | `HostFile>>primRead: name page: n into: bytes` | Reads page n into a byte object of 512 or more; answers the count (0-512) |
| 153 | `HostFile>>primWrite: name page: n from: bytes size: count` | Writes count bytes as page n |
| 154 | `HostFile>>primTruncate: name size: bytes` | Cuts the file to its first bytes (by copying) |
| 155 | `HostFileDirectory>>primCreate: name` | A new empty file, replacing any |
| 156 | `HostFileDirectory>>primDelete: name` | Deletes it |
| 157 | `HostFileDirectory>>primRename: old to: new` | Renames it |
| 158 | `String class>>fromHostFile: name` | The whole file (up to 60,000 bytes) as a String, LF made CR: the bootstrap |
| 159 | `HostFile>>primSnapshotName: name` | The next snapshot (97) is written to this file (`beSnapshotFile`) |
| 160 | `HostFileDirectory class>>primSavePrefix` | The name the emulator's menu's save asks for (without `.im`) |

None of them changes, makes, renames or deletes `VirtualImage` : they fail.

Names are Strings or Symbols, 1 to 123 characters, without `/` or `\`.
A primitive fails on a bad argument or a storage error; the Smalltalk
methods then report an error.

**Snapshot (97).** The VM collects the garbage, stores the active context
in its process, and writes the image (in image-format.md's format, to a
temporary file then renamed) to the file named by 159, or else the file
the image was loaded from. The running system gets nil as the answer; the
image written resumes with the receiver, so `snapshotAs:thenQuit:` can
tell them apart. The emulator keeps the name in its settings, and
the VM starts from that image when it is not given `-image`.

**The emulator's menu's save.** HostFiles.st also starts a process waiting on
the global `SaveRequests`; the menu signals it, and the process runs
`Smalltalk snapshotAs: HostFileDirectory primSavePrefix thenQuit: false`.
The VM does not save the image itself between bytecodes: the image's own
save also prepares the Delays and, on resuming, reconnects the display,
cursor, input and timer (`Smalltalk install`), which the VM alone cannot.
