# The machine

In `source/components` :

| | |
| --- | --- |
| `smalltalk/` | What the rest use, in `smalltalk_module.h` : load, run, pause, step, breaks, save, and looking at what is in it. `machine.c` runs 5000 bytecodes at a time, and sees when it is idle. `debugger/` is the Scroll Lock one |
| `objmem/` | The object memory : reading and writing an image, allocating, and collecting garbage |
| `interp/` | The interpreter (`interp.c`), primitives, files (`files.c`), clocks, Xerox's traces, and `inspect.c`, which describes contexts, bytecodes and objects |
| `bitblt/` | `copyBits` |
| `screen/` | Shows Smalltalk's screen, and its cursor. On the board that is done by core 1 |
| `input/` | The mouse and keyboard, as the words that the image reads. It has its own pointer, and makes Shift and the left button, or the wheel, the middle one |

`source/smalltalk-80` is the application : `main.c` (starting, options), `menu.c`, `settings.c`, `script.c` and `bbtest.c`.

## Its ideas

- **An object is a 16 bit number**, twice its place in a table. `../development/vm.md` and `image-format.md` have the details.
- **Contexts are used again**, if nothing else can refer to them. Most of the speed is from that : `../development/benchmark.md`.
- **Idle** is three turns in which the image asked where the mouse is, drew nothing, and left nothing unread. Then it waits for the next frame, or the timer.
- **At speed 0** there is a clock that is only its own, so a run is the same each time.

## Its odd ways

- `INTRun()` must stay in one piece. If the compiler makes two of it, or `cycle()` is used anywhere else, what they call isn't inlined, and it is a sixth slower. It says `noclone` for that reason.
- `VirtualImage`, in any mixture of capitals, is never written : `files.c`, `_NameToChange()` and `INTSnapshot()`. Every way of changing a file has to go through the first.
- The last three bytes of a method aren't bytecodes. They are where its source is.
- Saving is done by the image, not by the emulator, as it has to put away its screen, timers and files first. The menu asks it, through `SaveRequests`, which `HostFiles.st` makes.
