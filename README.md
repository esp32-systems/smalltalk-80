# Smalltalk-80

An emulator of the machine that Smalltalk-80 runs on, for the Olimex ESP32-P4-PC board and the PC. It was written from the "Blue Book" of 1983, and runs Xerox's own image of that year unchanged : windows, menus, browsers, compiler and all.

**You need Xerox's image, which isn't in it**, as Xerox never gave permission for that. `getroms.py` fetches it from where it has been published since 2006 : [the image](documents/roms.md).

On the board it does the image's own benchmarks about 6 times as fast as a Dorado, which was the fastest Smalltalk machine of 1983.

| | |
| --- | --- |
| [Installing it](documents/install.md) | On the board, Linux or Windows |
| [Using it](documents/usage.md) | The mouse, the first steps, saving, the keys, the menu, and building it |
| [The image](documents/roms.md) | What is needed, where it is, and whose it is |
| [Files](documents/files.md) | Getting text in and out |
| [Controlling it from a PC](documents/control.md) | |
| [Enhancements](documents/enhancements.md) | What a real one didn't have |
| [Limits](documents/limits.md) | What it doesn't do |
| [What it was checked with](documents/validation.md) | |
| [To do](documents/todo.md) | |

`documents/components` describes the parts, and `documents/development` how it is worked on.

By Paul Robson and claude.ai. The licence is the GPL, version 2 or later : see [LICENSE](LICENSE), and [NOTICE](NOTICE) for the parts by others.
