# What was tried

On the PC, 27th December 2026, unless it says otherwise.

## The tests

`python3 source/tests/smalltalk-80/run.py` : none is wrong. `development/tests.md` says what they check.

- **Xerox's own traces** of the image's first bytecodes, which it sent out so that people could check a new machine : trace 3 (sends, primitives and returns) is the same in all its 615 lines, and trace 2 (each bytecode's number too) in all 609. The names it prints beside the numbers weren't compared.
- **BitBlt**, 6000 random cases in all sixteen ways, against a slow one in Python.

## Xerox's image

- Starts, and draws its windows.
- `HostFiles.st` filed in. Sums, fractions, floating point and `100 factorial`. A file written, and read on the PC.
- A method compiled, saved, and used after a restart. Its source is in `Smalltalk-80.changes`.
- 1280 x 720, and that again after a restart.
- The window's menu by the middle button, by Shift and the left one, and by the wheel : the same picture in every dot.
- Saving, and writing to `VirtualImage` on purpose : it was the same in every byte.
- The pictures are the same as those of the version before this one, and it is as fast.

## On the board

With the version before this one. **This one has only been compiled for it.**

- The image's own benchmarks, 21st December 2026 : `development/benchmark.md`.
- The owner used it, 27th December 2026 : the mouse, with Shift and the wheel, and 1280 x 720.
