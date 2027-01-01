# Using it

`install.md` is for putting a ready made version on. Xerox's image has to be fetched first : `roms.md`.

## On a PC

```
make -C source/smalltalk-80 emulator
python3 source/scripts/getroms.py
build/smalltalk-80 -load build/roms/smalltalk-80/VirtualImage
```

It needs a C compiler, CMake and SDL3. `build/smalltalk-80 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-load <file>` | An image from anywhere on the PC. Its directory is then the storage, so its other files are found |
| `-image <path>` | An image on the storage |
| `-storage <dir>` | Where the "SD card" is |
| `-speed 0` | Flat out, by a clock of its own, which goes on when there is nothing to do |
| `-type <text>` | Type this. `\n` is Return, `\e` Escape, and `\p` waits for a second |
| `-frames <n>` `-screenshot <file>` | Run for so many sixtieths of a second, then save the picture |
| `-script <file>` | Moves, clicks, typing and pictures, from a file |
| `-trace <n>` `-trace2 <n>` | Print the first bytecodes as Xerox's traces 3 and 2 do |
| `-gccheck` `-bbtest <n>` `-report` | For the tests, and what it did |
| `-debug` | Start stopped, in the debugger |
| `-headless` `-control [port]` | No window, and `control.py` |

It starts the image that was used last, or `VirtualImage`. When Smalltalk quits, so does the program. On the board, the menu opens.

## The mouse

Smalltalk has three buttons, and calls them by colours.

| Button | Colour | What it is for |
| --- | --- | --- |
| Left | Red | Selects, and points |
| Right | Yellow | The menu of what is in the window, such as **do it**. On the grey background, the screen menu |
| Middle | Blue | The window's menu : move, frame, collapse, close |

A menu is only there while its button is held. Let go on a command to choose it, or outside the menu for none.

Without a good middle button, either :

- **Shift + left** (or Alt + left). Hold it as you would the middle one.
- **Turn the wheel.** The menu opens and stays. Point at a command, then click left, or turn the wheel again, to choose it. "Wheel" in the emulator's menu turns this off.

## First steps

Click in the System Workspace, on the right, to bring it to the front. Click again at the end of a line. Type `3 + 4` and press **Escape**, which selects what was just typed. Hold the right button, and let go on **print it**.

**Then file in `HostFiles.st`**, so that Smalltalk can use files. Do this once :

1. Type this in the workspace, all of it, and press Escape :

   ```
   String class compile: 'fromHostFile: aName <primitive: 158> ^nil' classified: 'host files'. (ReadWriteStream with: (String perform: #fromHostFile: with: 'HostFiles.st')) reset; fileIn
   ```

   `^` is shown as an arrow up. From a PC, `control.py type` can type it.

2. Hold the right button, and let go on **do it**. The System Transcript says "Host files installed".
3. Save : below.

The browsers then show methods as they were written, and what you change is kept in `Smalltalk-80.changes`. `files.md` has more.

## Saving

Hold the right button on the grey background, and let go on **save**. It keeps everything : the windows, the size of the screen, and what you have written. It asks for a name, and writes `snapshot.im` unless you give another. "Save it" in the emulator's menu does the same without asking. The image that was saved last is the one that starts next time.

**`VirtualImage` is never written over**, however you save. To go back to it, choose it with "Image" in the emulator's menu.

## The size of the screen

Xerox's image starts with a screen of **640 x 480**, one bit a dot (black or white). It is shown dot for dot in the middle of the 1280 x 720 display, with a grey border. To fill the display :

1. Click in the System Workspace, at the end of a line.
2. Type this, and press Escape :

   ```
   DisplayScreen displayExtent: 1280@720
   ```

3. Hold the right button, and let go on **do it**.

It changes at once. `640@480` puts it back. 1280 x 720 is the largest. This was tried on the PC and the board on 27th December 2026.

It is forgotten when Smalltalk is started again, unless you save.

## The keys

They are as on your keyboard. `_` is shown as an arrow to the left, which is Smalltalk's `:=`, and `^` as an arrow up, which returns a value.

| | |
| --- | --- |
| Escape | Select what was just typed |
| Ctrl-C | Interrupt what is running |
| Ctrl-F11 | The emulator's menu |
| Scroll Lock | Its debugger |
| Ctrl-Escape | Load the image again, as it was last saved |

What is typed goes to the window that the pointer is in.

## The emulator's menu

Arrow keys move and change, and Return chooses. What you choose is kept in `smalltalk-80.cfg`, which is in `/software/smalltalk-80` on the board. In a list, a letter goes to the next name that starts with it.

- **Image** : choose one to start. It is remembered.
- **Save it** : in its own file, or `snapshot.im` if it is `VirtualImage`. It needs `HostFiles.st`.
- **Load it again** : as it was last saved.
- **Wheel** : "Middle button", or "Does nothing".
- **Objects** and **Memory** : how much is in use. There can be 32768 objects.

With no image, or one that can't be used, it opens by itself, says why, and lists the files that are needed.

## The debugger

It is under Smalltalk's own one, for when that can't be used. Scroll Lock stops everything and shows it.

| | |
| --- | --- |
| Top left | The method's bytecodes. `>` is the next one |
| Top right | The contexts : what called it, and what called that |
| Middle left | The receiver, its temporaries and its stack |
| Right | An object's fields, or memory |

| Key | |
| --- | --- |
| F7 F8 | One bytecode, or over a send |
| F9 | A breakpoint at the bytecode that is chosen, or take it away |
| F5 or Escape | Go on |
| Up, Down | Another context |
| Page Up, Page Down | Another bytecode |
| Left, Right, Return | A field of the object, and look at what is in it |
| R T | Look at the receiver, or the next thing on the stack |
| 0 to F | An address to look at |
| M | An object, or memory |
| Tab | See the display while it is held |

## Controlling it from the PC

`source/scripts/control.py -h` lists what it can do : copy files, start images, type, use the mouse, take pictures, look at objects and measure. `--port tcp:localhost:6565` is for the PC version, started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. `control.md` has all of it.

**The board has no clock**, so Smalltalk thinks that it is 1970. `control.py clock` tells it the time.

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
