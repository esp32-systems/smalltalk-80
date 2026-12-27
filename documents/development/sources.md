# Where things came from

Everything here is kept outside the repository, in `/aux/systems/waiting/smalltalk-sources/`.
Outside material is reference only: read, and used to check results, never
copied into the project (see plans.md, Rules).

## Books

| File | What |
| --- | --- |
| `bluebook/Bluebook.pdf` | Goldberg and Robson, *Smalltalk-80: The Language and its Implementation* (Addison-Wesley, 1983). 742 pages, with a text layer (OCR, letter-spaced in places). Part Four (chapters 26-30) is the formal specification of the virtual machine. From Stéphane Ducasse's free books archive, `https://rmod-files.lille.inria.fr/FreeBooks/BlueBook/Bluebook.pdf`. |
| `blue-book-src/VMsrc/` | The Blue Book's Part Four Smalltalk code, keyed in by Mario Wolczko in 1985, one file per method, grouped as the book groups them (ObjectMemory, Interpreter, BitBlt; `All/` repeats them). Easier to search than the PDF. Extracted from `VMsrc.shar` with `tools/unshar.py` (the shar is not run). |
| `greenbook/BitsOfHistory.pdf` | Krasner (ed.), *Smalltalk-80: Bits of History, Words of Advice* (1983). 354 pages, scan only, no text layer. The first implementations, their measurements and the standard benchmarks. Same archive, `FreeBooks/BitsOfHistory/BitsOfHistory.pdf`. |

## The Xerox distribution

From Mario Wolczko's page, `http://www.wolczko.com/st80/`, which has the
contents of the original Xerox Version 2 tape (as sent to licensees) and
a scan of the booklet that came with it.

| File (`xerox-image/`) | What |
| --- | --- |
| `VirtualImage` | The image, 596,128 bytes. Copyright 1983 Xerox Corp. |
| `Smalltalk-80.sources` | The sources file (supplied to Wolczko by Dan Ingalls). |
| `trace2`, `trace3` | Xerox's traces of the first bytecodes the image runs: trace 2 the bytecodes, sends, returns and primitives of the first ~512 bytecodes; trace 3 the sends, primitives and returns of the first ~1982, indented by depth. The format is in the manual, pp. 8-9. Trace 1 (every memory reference, first ~100 bytecodes) was on the tape but is not in this copy. |
| `class.oops` | OOPs of the classes, octal and hex. |
| `method.oops`, `xerox_method_index`, `method_table` | OOPs of the compiled methods, with their class and selector. |
| `ref-count-distribution` | Reference counts across the image's objects (Wolczko's). |
| `manual/manual.pdf` | The booklet that came with the tape: 90 pages, scan only. OCR text in `ocr/manual.txt` (`tools/ocr_pdf.sh`). |

The image carries "Copyright (c) 1983 Xerox Corp. All rights reserved."
The manual (p. 3) says it "is furnished under a license and may not be
used, copied, disclosed and/or distributed except in accordance with the
terms of said license". Wolczko has published it since 2006, but no
redistribution terms are given, so nothing of Xerox's is in this repository, or
in a release: `source/scripts/getroms.py` fetches the files (`../roms.md`).
On 27 December 2026 it was still there, and the same in every byte.

## Outside implementations (reference only)

| Where | What |
| --- | --- |
| `wolczko-vm/st/` | Mario Wolczko's C VM (Manchester, 1984-1990), for Sun and X11. Its README asks that it not be passed on without his permission: read only. `st/doc/` describes the I/O interface and event scripts; `st/tests/` has images, event scripts and method and class tables. |
| `wolczko-log` | Wolczko's diary of writing that VM in 1984. |

Others to look at if needed (not downloaded): Dan Banay's C++ VM and
Rochus Keller's, both of which run this image.

## Findings so far

- **No file system in the image.** Wolczko's `st/tests/README`: the
  unmodified Xerox 2.0 image has no file system access, so the browsers
  decompile methods instead of reading the sources file; his `X.image` adds
  a primitive that reads a whole file into a String, and a `fileIn`.
  Confirmed by the manual (p. 3: `Disk` and `SourceFiles` are nil; the
  workspace has code to build an *Alto* file system) and by the image (the
  only file primitives are AltoFile's 128 and 135).
- **The manual** (Xerox, 1983): Part 1 the tape and image format; Part 2
  the goodie files; Part 3 multiple inheritance; Part 4 errata in the Blue
  Book (recorded in vm.md); Part 5 a summary of the user interface.
- **Key mapping.** The same README: the unmodified image's key mapping
  assumptions are wrong for the X11 keyboard, so his `X.image` changes them.
  Our VM maps keys on the host side instead, so that the image stays
  unchanged.

## This program

Its shared parts (display, USB, keyboard, mouse, storage, the PC's runtime, the
menu, `control.py`) are those of the other emulators, last brought up to date from
Oberon's on 27 December 2026. The LT8912B driver is Espressif's, Apache 2.0.
The font is the Neo6502 firmware's, MIT. `NOTICE` has them all.

`tools/unshar.py` extracts a shell archive without running it, and
`tools/ocr_pdf.sh` reads a scanned PDF: they were for the material above.
