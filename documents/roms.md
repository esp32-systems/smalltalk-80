# The image

**Neither the program, its repository nor its releases have anything of Xerox's in them.** You fetch these, and they go in `/software/smalltalk-80` on the SD card :

| | Bytes | What | SHA-256 |
| --- | --- | --- | --- |
| `VirtualImage` | 596,128 | Smalltalk-80, version 2 : everything that was in the machine's memory | `cac3a2d9690e8353d9ccfd073b1199bd49b43b5989607032a06a185cd4f23a1c` |
| `Smalltalk-80.sources` | 1,411,072 | The text of its methods. Without it the browser shows them too, but with no comments or names of variables | `cad30b4cce6f87539a42a60192000730d8cd248aa85ec0d1d9e74938198b0f86` |
| `HostFiles.st` | | Ours, and in the release. It lets Smalltalk use files | |

They are also found at the top of the card. On the PC they are in the directory that the program is run in, or a `smalltalk-80` in it, or where `-storage` says.

## Getting them

```
python3 getroms.py                          in a release : makes a folder smalltalk-80, here
python3 getroms.py E:                       or on an SD card
python3 source/scripts/getroms.py           with the source : in build/roms/smalltalk-80
```

They are fetched from http://www.wolczko.com/st80/image.tar.gz, which is linked from http://www.wolczko.com/st80/. That is the page of Mario Wolczko, who wrote a Smalltalk-80 of his own at Manchester in 1984, and has the contents of the tape that Xerox sent. The site has no working `https`, so `getroms.py` checks each file's SHA-256, and keeps nothing that is different.

It was tried on 27th December 2026. The files were there, and the same in every byte as those that the emulator was written with.

## May they be published?

**No, as far as we know.** This is what there is :

- The image says "Copyright (c) 1983 Xerox Corp. All rights reserved."
- The booklet that came with the tape says that it "is furnished under a license and may not be used, copied, disclosed and/or distributed except in accordance with the terms of said license". Those licences were for the firms and universities that Xerox sent it to.
- Mario Wolczko's page has had them since 2006. It thanks Dan Ingalls, who led the work at Xerox, for the sources. It gives no terms, and doesn't say that anybody else may pass them on.
- We know of no later permission from Xerox, as there is for its Alto's software, through the Computer History Museum.

So they aren't given away here. Whether you may use them is for you to decide.
