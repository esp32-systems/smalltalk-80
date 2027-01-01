# Files

Xerox's image can only use an Alto's disk. `HostFiles.st` gives it ordinary files. `usage.md`, "First steps", has how to file it in, once.

Then the files are those in the image's own directory : `/software/smalltalk-80` on the SD card. There are no others, so a name can't have `/` in it.

| | |
| --- | --- |
| `(FileStream fileNamed: 'x.st') fileIn` | Read Smalltalk's own text files, such as those that **file out** makes |
| `(FileStream fileNamed: 'x.txt') contentsOfEntireFile` | All of a file |
| `f _ FileStream fileNamed: 'x.txt'. f nextPutAll: 'Hello'. f close` | Write one |
| **file out**, in the browser's menus | Write a method, class or category |

Smalltalk ends its lines with a CR.

| The emulator's | |
| --- | --- |
| `VirtualImage` | The original. Nothing in Smalltalk can change it |
| `*.im` | What was saved |
| `Smalltalk-80.sources` | The text of the methods |
| `Smalltalk-80.changes` | What you have written since. **Keep it with your image**, as the image only has the places in it |
| `smalltalk-80.cfg` | The settings |

To copy files to and from the card without taking it out, use `control.py put` and `get`. Don't while Smalltalk is using the same one.
