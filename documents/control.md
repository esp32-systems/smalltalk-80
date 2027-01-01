# control.py

`source/scripts/control.py` controls the emulator from a PC, while it runs. It is the same for all of these emulators. What is only for this one is in `machine.py`, beside it.

- **The board** is controlled through its USB-C port, the one that it is programmed by. It needs pyserial (`pip install pyserial`). `--port` is for a port that isn't /dev/ttyACM0. The board's log is off while it talks.
- **The PC version** has to have been started with `-control`. Then use `-r`, or `--port tcp:localhost:<port>` for another port.

```
python3 source/scripts/control.py <command> ...         the board
python3 source/scripts/control.py -r <command> ...      the PC version
```

`-h` lists the commands. `-t <seconds>` is how long `run` waits, and `-v` shows what is sent.

Numbers are in hex (`$` or `0x` may go before them, `#` for decimal), but counts of frames and seconds are in decimal.

## Files

| Command | What it does |
| --- | --- |
| `ls [dir]` | list the storage (SD card) |
| `get <file> [local]` | copy a file from the storage |
| `put <local> ... [file\|dir/]` | copy a file to the storage, or several into a directory |
| `rm <file> ...` | delete files, or empty directories |
| `mv <old> <new>` | rename a file |
| `mkdir <dir>` | make a directory |

## Disks, tapes and cartridges

| Command | What it does |
| --- | --- |
| `start [file]` | start an image that is on the storage, or the same one again |
| `save` | have the image save itself, in snapshot.im. HostFiles.st has to have been filed in |
| `install [directory]` | copy Smalltalk's files to /software/smalltalk-80 on the storage : VirtualImage, Smalltalk-80.sources and HostFiles.st. They are in build/roms/smalltalk-80 if you don't say |
| `try <local>` | copy a file from the PC to the storage, and start it |

## The machine

| Command | What it does |
| --- | --- |
| `reset` | turn it off and on |
| `pause` | stop it |
| `resume` | and let it go on |
| `run <frames>` | run that many frames (in decimal), then pause |
| `status` | paused or not, and the frame count |
| `speed [n]` | show or set the speed : 1-16 times, 0 flat out |
| `bench [seconds]` | run flat out for a time (default 10) : its speed |
| `cores [seconds] [speed]` | what each core is doing (default : 10 seconds, real speed) |
| `image` | which image is running, and what went wrong if something did |
| `clock` | tell the board the time : it has no clock |
| `profile [core] [lines]` | where the board's time goes, by function or line, over 2 seconds |

## Memory and registers

| Command | What it does |
| --- | --- |
| `peek <address> [count]` | show memory, as the CPU sees it |
| `poke <address> <byte> ...` | change memory |
| `frames` | the contexts, from the one that is running : which method each is in, and where |
| `processes` | the process that is running, then those that are ready to |
| `code [context]` | a context's method, as bytecodes. Give its address, all four digits, or which it is of frames, from 0 |
| `stack [context]` | its receiver, then its temporaries and what is on its stack |
| `object <address>` | an object, and its fields |
| `step [n]` | pause, and do this many bytecodes |
| `break [method offset]` | stop when it gets there, or not to if it did. With nothing, none of them |
| `check` | look through all of the memory for anything wrong |
| `collect` | collect all the garbage now |
| `memory` | how much the image uses, and what collecting has cost |

## Keys and joysticks

| Command | What it does |
| --- | --- |
| `key <keys> ...` | press keys, one after another. Those joined with + go together (ctrl+shift+a) ; scroll is the debugger's |
| `point [x y] [buttons]` | put the pointer at a place on the display, with buttons held : left, middle or right, or red, blue or yellow. Join them with +. With nothing, where it is |
| `click <x> <y> [button]` | press a button there, and let go of it. It is the left one if you don't say |
| `wheel <clicks>` | turn the mouse's wheel, where the pointer is |
| `type <text>` | type it ; \n is RETURN |

## The picture

| Command | What it does |
| --- | --- |
| `shot [local]` | save the display, as a PNG file (default shot.png), or a .ppm |
| `menu` | the emulator's menu, as text |

Old words that still work : `play` (try), `program` (start).

A script can use it too : `import control`, `link = control.Link("tcp:localhost:6565")`, then `control.Run(link,[ "type","hello\n" ])`.
