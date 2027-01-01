# Installing the Smalltalk-80 emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. You also need Xerox's Smalltalk-80 image. It isn't part of the download, as it is Xerox's, but a small program in the download fetches it for you.

## Getting the image

1. Install Python 3, if your PC hasn't got it.
2. Unpack the download. In a terminal, in its folder, type :

   ```
   python3 getroms.py
   ```

   On Windows it is `python getroms.py`.

That makes a folder called `smalltalk-80`, with three files in it : `VirtualImage`, `Smalltalk-80.sources` and `HostFiles.st`. `roms.md` says what they are, and whose.

## Installing it on the board

The download for the board contains a file called `smalltalk-80-board.bin`. You copy this to the board over USB with a program called esptool. There are three ways to do this. If you aren't sure, use the first.

### Using the ready-made esptool

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `smalltalk-80-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 smalltalk-80-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 smalltalk-80-board.bin
   ```

It takes about ten seconds. When it has finished, the board restarts and runs the emulator.

### Using Python

1. Open a terminal and install esptool by typing:

   ```
   pip install esptool
   ```

   On recent versions of Ubuntu, pip will refuse to do this. Type `sudo apt install pipx`, and then `pipx install esptool`, instead.

2. Plug a USB cable into your PC and the board's USB-C socket.
3. Go to the folder that contains `smalltalk-80-board.bin`, and type:

   ```
   esptool write-flash 0 smalltalk-80-board.bin
   ```

### Using a web browser

Espressif, who make the board's processor, have a web page called esptool-js that does the same job, so there is nothing to install. It needs Chrome or Edge on a computer. Firefox and Safari don't work.

1. Plug a USB cable into your PC and the board's USB-C socket.
2. Go to https://espressif.github.io/esptool-js/
3. In the "Program" section, click "Connect". Choose the board from the list that appears, and click "Connect" again.
4. Change the flash address to `0x0`. This is important, as the page suggests a different one.
5. Choose the file `smalltalk-80-board.bin`, and click "Program".
6. When it says that it has finished, unplug the board and plug it in again.

### Using the launcher

The steps above put this emulator on the board by itself. The launcher is a separate program that keeps up to seven emulators on the board, with a menu to choose one. **If the board has the launcher, don't use esptool for `smalltalk-80-board.bin`, as it replaces the launcher.** Do this instead :

1. If the board hasn't got the launcher yet, download `loader-board.bin` from https://github.com/esp32-systems/loader/releases/latest and put it on the board with esptool, at address 0. It replaces what is on the board now. The SD card isn't changed.
2. Get to the launcher's menu : hold Shift while the board is switched on, or press Shift-Pause while an emulator runs.
3. Hold Ctrl and press a number from 1 to 7, for the slot to use.
4. Choose **Smalltalk-80** in the list, and press Return. If it says GitHub, it is fetched from there, which needs a network cable in the board. Without one, first copy `smalltalk-80-board.bin` to the folder `/systems/binaries` on the SD card.
5. Press the slot's number to run it. It then starts by itself whenever the board is switched on, until you run another.

What this emulator needs on the SD card is the same either way. To update it, press Tab in the launcher's list : that fetches newer versions, and puts them in their slots. The launcher's own guide is at https://github.com/esp32-systems/loader/blob/main/documents/usage.md

### The SD card

1. Put an SD card in your PC. It has to be formatted as FAT32, as most are when you buy them.
2. Copy the folder `smalltalk-80`, with its three files, to the card. It goes at the top, not in another folder.
3. Put the card in the board, and turn it on.

You also need a USB keyboard and a USB mouse. `usage.md` explains the mouse, which Smalltalk uses for almost everything.

### Updating

To install a newer version, copy its `smalltalk-80-board.bin` to the board in the same way. This doesn't change the SD card, so you keep your images and settings.

### If it doesn't work

**It says "There is no image".** The three files aren't where they should be. They go in a folder called `smalltalk-80`, at the top of the card.

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use. On Windows, Device Manager shows this under "Ports":

```
esptool.exe --port COM3 write-flash 0 smalltalk-80-board.bin
```

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Linux

Unpack the Linux download. In its folder, run `python3 getroms.py` once, and then `./smalltalk-80`. It was built on Ubuntu 24.04, so it needs that or something newer.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\smalltalk`. Keep `smalltalk-80.exe` and `SDL3.dll` together, as the program needs both.
2. Fetch the image, as above. The folder `smalltalk-80` should then be beside the program.
3. Double-click `smalltalk-80.exe`. Smalltalk starts, with its windows on a grey background.

Windows may warn you that it doesn't recognise the program, because it isn't signed. Click "More info", then "Run anyway".

## What now?

`usage.md`, "First steps". Do those once, so that Smalltalk can use files, and then save.
