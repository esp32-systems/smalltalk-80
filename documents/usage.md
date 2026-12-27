# Using it

## The mouse

Smalltalk has three buttons, and calls them by colours.

| Button | Colour | What it is for |
| --- | --- | --- |
| Left | Red | Selects, and points |
| Right | Yellow | The menu of what is in the window, such as **do it** ; on the grey background, the screen menu |
| Middle | Blue | The window's menu : move, frame, collapse, close |

A menu is only there while its button is held. Let go on a command to choose it, or outside the menu for none.

Without a good middle button, either :

- **Shift + left** (or Alt + left). Hold it as you would the middle one.
- **Turn the wheel.** The menu opens and stays. Point at a command, then click left, or turn the wheel again, to choose it.

**Print Screen** opens the emulator's own menu : choose an image, save, reset.

## The size of the screen

Xerox's image starts with a screen of **640 x 480**, one bit a dot (black or white). It is shown dot for dot in the middle of the 1280 x 720 display, with a grey border. To fill the display :

1. Click in the System Workspace, at the end of a line.
2. Type this, and press Escape, which selects what was just typed :

   ```
   DisplayScreen displayExtent: 1280@720
   ```

3. Hold the right button, and let go on **do it**.

It changes at once. `640@480` puts it back. 1280 x 720 is the largest. This was tried on the PC and the board on 27th December 2026.

It is forgotten when Smalltalk is started again, unless you save.

## Saving

Hold the right button on the grey background, and let go on **save**. It keeps everything : the windows, the size of the screen, and what you have written.

**File in `HostFiles.st` first** (README.md, "First steps"). Then it asks for a name, and writes `snapshot.im` unless you give another. **If you haven't, it saves over `VirtualImage` itself**, so keep a copy. On the board, `control.py install` copies the original back.
