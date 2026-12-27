# The tests

`python3 source/tests/smalltalk-80/run.py` needs `build/smalltalk-80`, and takes about half a minute. `run.py control` is only the part called that.

| Part | |
| --- | --- |
| `own` | A small image, made by `tiny.py`. It adds up, draws, collects garbage and quits |
| `bitblt` | 6000 random BitBlt cases, against `source/scripts/bbcheck.py`, which does them a dot at a time as the book says |
| `bad` | No image, five sorts of bad one, and 60 with bytes changed at random. It has to say so, or run, but not crash |
| `save` | An image called `VirtualImage` that saves itself. Its SHA-256 has to be the same after, and `snapshot.im` has to start next time. Where images are looked for |
| `control` | `control.py`, the menu, breakpoints and the debugger, with its colours |
| `xerox` | Xerox's traces 2 and 3. The middle button three ways. Files, changes, 1280 x 720, saving, starting again, and writing to the original on purpose |

Only `xerox` needs Xerox's files, in `build/roms/smalltalk-80` : `python3 source/scripts/getroms.py -traces`. Without them it is left out, as it is on GitHub. All of memory is checked after each garbage collection.

To look at one thing, `-script` takes a file : `wait <ms>`, `move <x> <y>`, `press red|yellow|blue`, `release`, `shift down|up`, `wheel <n>`, `type <text>`, `key sysrq|up|down|enter|esc`, `shot <file>`, `quit`. Places are on Smalltalk's screen.

## Speed

There is no test of it. To compare two versions, time this in both, on the same core, with **print it** : `Time millisecondsToRun: [1 to: 200 do: [:j | 1 to: 5000 do: [:i | (i * 3) printString size]]]`.
