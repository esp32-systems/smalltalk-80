#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Fetch Xerox's Smalltalk-80 image, and its sources, from where they are published
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       getroms.py [-traces] [directory]
#
#       With no directory they go in build/roms/smalltalk-80, where the tests and "control.py install" look. With one, such
#       as an SD card's, they go in a directory smalltalk-80 in it, which is where the emulator looks. HostFiles.st, which
#       is ours, is put with them. -traces fetches Xerox's traces too : only the tests want those.
#
#       They are Xerox's, and aren't free : see documents/roms.md. What is there already isn't fetched. The site has no
#       https that can be checked, but the SHA-256 of each file is.
#
import hashlib,io,os,shutil,sys,tarfile,urllib.request

ADDRESS = "http://www.wolczko.com/st80/image.tar.gz"                            # Mario Wolczko's copy of the tape. 823116 bytes
HERE = os.path.dirname(os.path.abspath(__file__))
FILES = {                                                                       # SHA-256 of each
    "VirtualImage":"cac3a2d9690e8353d9ccfd073b1199bd49b43b5989607032a06a185cd4f23a1c",
    "Smalltalk-80.sources":"cad30b4cce6f87539a42a60192000730d8cd248aa85ec0d1d9e74938198b0f86",
}
TRACES = {
    "trace2":"b6b42ecdc4e52381e85ef30fde9669656ae1e665604819dd3ab04a4f06c8cd72",
    "trace3":"a758b528a3b3c89b2dc0d0b2ca8a9d561da6cf74a2817062acb6560c809f50ef",
}

def Fetch(directory,wanted):
    missing = [ n for n in wanted if not os.path.exists(os.path.join(directory,n)) ]
    if not missing: return
    print("Fetching",ADDRESS)
    try:
        with urllib.request.urlopen(ADDRESS,timeout = 120) as r: data = r.read()
        with tarfile.open(fileobj = io.BytesIO(data)) as tar: found = { n:tar.extractfile(n).read() for n in missing }
    except (OSError,KeyError,tarfile.TarError) as e: sys.exit("They can't be fetched : {0}".format(e))
    for name in missing:
        if hashlib.sha256(found[name]).hexdigest() != wanted[name]: sys.exit(name + " isn't the right one, so nothing has been kept")
    for name in missing:
        with open(os.path.join(directory,name),"wb") as f: f.write(found[name])

def HostFiles(directory):                                                       # Beside this in a release
    for place in (HERE,os.path.join(HERE,"../image")):
        if os.path.exists(os.path.join(place,"HostFiles.st")):
            shutil.copyfile(os.path.join(place,"HostFiles.st"),os.path.join(directory,"HostFiles.st"))
            return
    print("HostFiles.st isn't here, so put that there too")

def Main():
    words = [ w for w in sys.argv[1:] if w != "-traces" ]
    if len(words) > 1 or any(w.startswith("-") for w in words): sys.exit("getroms.py [-traces] [directory]     fetches Xerox's image, and its sources")
    if words and not os.path.isdir(words[0]): sys.exit("There is no directory " + words[0])
    if not words and not os.path.isdir(os.path.join(HERE,"../components")): words = [ "." ]     # (In a release)
    directory = os.path.normpath(os.path.join(words[0],"smalltalk-80") if words else os.path.join(HERE,"../../build/roms/smalltalk-80"))
    os.makedirs(directory,exist_ok = True)
    Fetch(directory,dict(FILES,**(TRACES if "-traces" in sys.argv else {})))
    HostFiles(directory)
    print("They are in",directory)

if __name__ == "__main__": Main()
