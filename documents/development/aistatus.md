# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**It works on the PC, with every test passing, and is ready for release but for trying it on the board** (27th December 2026). The version before this was used on the board by the owner, and was fine. This one, with the other emulators' menu, debugger and settings, has only been compiled for it : `../todo.md`.

It isn't on GitHub.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Nothing of Xerox's goes in the repository or a release** : not the image, its sources, its traces, or a picture of the book. `../roms.md`.
- The history was rewritten once, on 27th December 2026, to take out books that weren't ours. Don't bring back an old copy.
- Outside implementations are only for reading : `sources.md`.

## What is where

`../components/smalltalk.md` has the parts, and their odd ways. The technical documents here are `vm.md`, `image-format.md`, `primitives.md`, `hardware.md` and `benchmark.md`. `source/scripts/stimage.py` looks inside an image, on the PC.
