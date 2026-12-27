# GitHub, and putting it on the board

The repository is https://github.com/esp32-systems/smalltalk-80. `.github/workflows/build.yml` has GitHub build three things, each time `main` is pushed (unless only `development` or `components` documents changed) :

| | |
| --- | --- |
| `smalltalk-80-linux` | The program, and SDL3. Built on Ubuntu 24.04, so for that or newer |
| `smalltalk-80-windows` | The program, and SDL3. It is built on Linux, then started on Windows |
| `smalltalk-80-board` | One file for the board, `smalltalk-80-board.bin` |

They are at the bottom of the run's page, under "Actions", and are kept for 90 days. Each has the licence, the documents, `getroms.py` and `HostFiles.st`, but nothing of Xerox's. Linux runs the tests that don't need Xerox's image, and Windows runs a small image of our own.

**The repository isn't on GitHub yet.** The address is what it would be.

## A release

**First check that it basically works, on the PC and on the board** (the owner, 25th December 2026), with the commit that is to be released :

1. On the PC, fetch Xerox's files, and look at the picture that this leaves, which should have three windows :

```
python3 source/scripts/getroms.py -traces
build/smalltalk-80 -load build/roms/smalltalk-80/VirtualImage -headless -speed 0 -frames 300 -screenshot 1.ppm
```

2. Run the tests in `tests.md`. All should pass, and none should be left out.
3. When GitHub has built it, `python3 source/scripts/flash.py` puts its file on the board, if the owner says that the board can be used. Then `control.py` : `install` for the card, `reset`, `image`, `shot`, `check`, and `cores`.

If all that is right :

```
git tag v1.0
git push origin v1.0
```

That builds them again, and makes a release with all three, the documents and the licence.

**Then test the release's own files**, as they were built again : download all three from it, run the Linux and Windows programs, and put its `.bin` on the board. Write in the release what was checked.

## The board

| | |
| --- | --- |
| `python3 source/scripts/flash.py` | Fetch GitHub's latest, and put it on the board. It needs `gh`, signed in |
| `python3 source/scripts/flash.py smalltalk-80-board.bin` | A file |
| `esptool write-flash 0 smalltalk-80-board.bin` | The same, with nothing from here : `../install.md` has it for users |
| `make upload`, in `source/smalltalk-80` | Build it here, and send it. Quickest when changing the code |

The SD card isn't touched. Anything in the flash's `nvs` part is cleared, but nothing is kept there.

## The Windows version, here

`make windows`, in `source/smalltalk-80`, makes `build/windows/smalltalk-80.exe`. It needs `gcc-mingw-w64-x86-64`. Wine runs it.
