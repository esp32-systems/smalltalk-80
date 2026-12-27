# The Machine, as the Image Sees It

What the VM provides to the Xerox image: the display, cursor, mouse,
keyboard, clocks and files. The board itself (the ESP32-P4-PC: HDMI, USB,
SD card) is as `/aux/claude/c65-emulator/documents/hardware.md` describes;
the PC version uses an SDL3 window and a directory for the SD card.

Sources: the Blue Book pp. 647-653 (primitives.md), the Xerox manual
(`smalltalk-sources/ocr/manual.txt`, including its errata), and the image's
own code, read with `source/scripts/stimage.py`.

## Display

| | |
| --- | --- |
| Size | 640 × 480, one bit per pixel. The manual: "The screen will be 640 by 480 pixels". |
| Changing it | `DisplayScreen displayExtent: aPoint` (an expression for it is in the start-up SystemWorkspace). The width is truncated to a multiple of 32, the height to a multiple of 2. |
| Bitmap | The bits of the DisplayScreen last sent `beDisplay` (primitive 102): a DisplayBitmap, rows of `width / 16` words, top row first; in each word the most significant bit is the leftmost pixel. **1 is black**, 0 white. |
| Refresh | The Blue Book: about 60 times a second, from the last `beDisplay`. |

Note: the `Display` object saved in the image is 640 × 100 (a 4,000-word
bitmap). How it becomes 640 × 480 when the image starts (an image start-up
method, or the workspace expression) is found when the interpreter first
runs it (stage 4/6).

**On the HDMI output (1280 × 720)** the Smalltalk screen is shown at 1:1,
centred: the image's 640 × 480 in a frame. A larger screen is set from
Smalltalk, up to the whole 1280 × 720 (do it in any text pane):

    DisplayScreen displayExtent: 1280@720

The VM follows the Display's size (and its object) each frame, centres it,
and keeps the mouse within it. Back to the original with
`DisplayScreen displayExtent: 640@480`. Save the image to keep the size.

The PC window shows the Smalltalk screen at a whole-number scale.

## Cursor

A 16 × 16 Form, the last sent `beCursor` (primitive 101), ORed onto the
screen at the cursor location. The location follows the mouse when linked
(`cursorLink:`, primitive 92) and is moved by `primCursorLocPut:` (91).
The host's own pointer is hidden over the Smalltalk screen.

## Mouse

Three buttons, named by colour. The Blue Book's table (p. 650) has 128 and
130 the wrong way round; the manual's errata correct it ("page 650 128 <=>
130"), and the image agrees: `InputState>>keyAt:put:` sets bit
`1 << (device - 128)` of its button state, and `InputSensor` tests red as 4,
yellow as 2 and blue as 1.

| Button | Use in the image | Device number | PC / USB mouse |
| --- | --- | --- | --- |
| Red | Select, point | 130 | Left |
| Yellow | Text and contents menu | 129 | Right |
| Blue | Window menu | 128 | Middle (wheel click) |

With no middle button: Alt or Shift + left is blue, by what is down when left
goes down. Turning the wheel presses blue and holds it, as a menu is only
there while its button is down; any button, or turning it again after 0.3s,
lets it go.

Mouse position: input words of types 1 and 2 (primitives.md), in screen
pixels, origin top left; no more often than the sample interval (94).

## Keyboard

The image expects an **undecoded** keyboard, the Alto's:

- each key reports down and up (input words types 3 and 4) with the
  **unshifted** ASCII of its keytop (the A key 97 `a`, the 2 key 50);
- shift, control and lock are separate devices: left shift 136, right shift
  137, control 138, lock 139;
- the image turns key + shift/control/lock into a character with its
  `DefaultKeyboardMap`, a 1,280-byte String indexed by
  key + 256 (shift) + 512 (control) + 1024 (lock, if neither) + 1; 255 means
  no character.

Things the map shows about the Alto keyboard:

| Key | Gives | Shifted |
| --- | --- | --- |
| `_` (95) | `_`, shown as ← (assignment) | `^` (94), shown as ↑ (return) |
| `6` | `6` | `~` |
| `-` | `-` | 21 |
| `'` | `'` | `"` |
| line feed (10) | 30 | |
| escape (27) | 160 | |
| delete (127) | 173 | |
| 140-145 (Alto keys with no ASCII) | 158, 29, 25, 174, 187, 190 | |

Control with a letter or digit gives the editor's codes (emphasis, fonts
and so on, e.g. control-B 166, control-F 12); control-C (down) is the user
interrupt.

**Mapping a PC keyboard.** The VM does not change the image's map. It
translates host characters instead: for each character typed on the PC it
finds the Alto key and shift state that the image's map turns into that
character, and sends those key down / up words (with shift down and up
round them if needed). So `^` on the PC sends shift + `_`, `~` sends
shift + `6`. Keys that are not characters:

| PC key | Sent as |
| --- | --- |
| Backspace | 8 |
| Tab | 9 |
| Return / Enter | 13 |
| Escape | 27 |
| Delete | 127 |
| Ctrl + key | control (138) down, the key, control up |
| Caps Lock | lock (139) |

The table is built from the image's `DefaultKeyboardMap` when the image
loads, so a changed map in a saved image still works.

## Clocks

| | |
| --- | --- |
| Seconds clock (98) | Seconds since midnight before 1 January 1901, local time. |
| Millisecond clock (99) | Milliseconds since the VM started, 32 bits, wrapping. |
| Timer (100) | Signals a semaphore at a millisecond clock value. |

Both clocks are written into 4-byte LargePositiveIntegers, least
significant byte first.

**Time zone.** The image's `Time class>>currentTime:` treats the seconds
clock as GMT and applies a zone of its own, its literal 4: a
LargePositiveInteger, 16505 in the Xerox image, which it decodes as 8
hours west (bits 11-14, the sign meaning west when positive), minutes from
another literal (bits 9-14 of 305), and US summer time between the
Sundays before days 121 and 305 (the low 9 bits of each; 366 means
none). Because this VM's clock is local time, as the Blue Book defines it,
the VM sets that literal to 366 when the image starts (0 hours, no summer
time; `INTSetLocalTimeZone`). The image then shows the host's local time.
On the board, with no time zone, that is GMT.

## Files

None in the unmodified image (primitives.md, Files): the only file code is
`AltoFile`, which drives an Alto's disk through primitives 128 and 135. The
globals `Disk` and `SourceFiles` are nil, so methods are decompiled when
browsed.

**Host files.** `HostFiles.st` (in `source/smalltalk`, copied to the
storage by the PC build and by `control.py install`) adds files on the
storage: the SD card's top directory on the board, `source/runtime/storage`
on the PC. To file it in, type this into a browser's code pane or a
workspace, select it, and choose **do it**:

    String class compile: 'fromHostFile: aName <primitive: 158> ^nil' classified: 'host files'. (ReadWriteStream with: (String perform: #fromHostFile: with: 'HostFiles.st')) reset; fileIn

(`perform:` keeps the compiler from asking about the new selector.) The
last chunk sets `Disk` to a HostFileDirectory and `SourceFiles` to
`Smalltalk-80.sources` (read only) and `Smalltalk-80.changes` (made if it
is not there), so the browsers show the source and changes are logged.
Then save (screen menu, **save**; the default name `snapshot` writes
`snapshot.im`), and it is kept. The usual FileStream messages then work,
for example `(FileStream fileNamed: 'x.st') fileIn` and the browsers'
file out.

The sources file format (for stage 8): chunks separated by `!`, as in
fileIn/fileOut. Each CompiledMethod's last three bytes point to its source,
**least significant byte first**: position = last byte (low 6 bits) ×
65536 + middle byte × 256 + first byte, and the top two bits of the last
byte are the file (0 Smalltalk-80.sources, 1 Smalltalk-80.changes). Found
by checking that the text at each position starts with the method's
selector (`stimage.py source`).

## Board clock

The board has no clock of its own. `control.py` sets it each time it
connects (the CLOCK command, with the PC's local time), so the image's
date and time, and its snapshots' dates, are right after any `control.py`
command. Until then it counts from 1970.

## System menu

**Print Screen** opens it, over the Smalltalk screen, which stops while it
is open. It lists the images on the storage (`VirtualImage` and `*.im`).
Up and down choose; **Return** starts the image chosen (the VM starts from
it from then on, through `lastimage`); **S** has the image save itself
(as the screen menu's save; needs HostFiles.st), to its own `.im` or to
`snapshot.im`; **R** loads the running image again; **Print Screen**,
**Escape** or **Backspace** close it.

## Snapshot and quit

| | |
| --- | --- |
| Snapshot (97) | Writes the image, in the format in image-format.md, to the file the image names (`save` : `<name>.im`), else the file it was loaded from; records the name in `lastimage`, which the VM starts from next time (primitives.md, Files). |
| Quit (113) | PC: exit. Board: back to the system menu (stage 10), or restart. |

## Start-up screen

Grey while the image loads; **red** if it cannot be loaded (on the board:
`VirtualImage` is not in the SD card's root, or is damaged; the serial log
says which).
