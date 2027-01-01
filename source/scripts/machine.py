#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to Smalltalk-80 in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "Smalltalk-80"
GREETING = "SMALLTALKCONTROL"
ROMS = ""
HAS = "try profile type menu"
FRAME_RATE = 60
CPU = "Bytecodes"
ADDRESS_DIGITS = 6
PLAYERS = {}
START_DIRECTORY = "/software/smalltalk-80"
LOAD_AT = None
TYPING = None

BUTTONS = { "none":0,"left":1,"red":1,"right":2,"yellow":2,"middle":4,"blue":4 }
FILES = [ "VirtualImage","Smalltalk-80.sources","HostFiles.st" ]

def Items(reply):                                                               # Each is a number, and some text : [ (number, text) ]
    items = [ item.split(":") for item in reply.split() ]
    return [ (int(i[0],16),bytes.fromhex(i[1]).decode("latin-1")) for i in items if len(i) == 2 ]

def ShowItems(items):
    for value,text in items: print(" {0:04x}  {1}".format(value,text))

def Address(word):                                                              # An object, in hex as they are shown
    try: return int(word,16)
    except ValueError: raise ControlError("{0} isn't an address, in hex".format(word))

def TheContext(words):                                                          # Its address, or which it is (0 is what is running)
    if not words: return 0
    return Address(words[0]) if len(words[0]) >= 4 else int(words[0])

def Word(n): return "{0:X}".format(int(n) & 0xFFFF)

def Buttons(word):                                                              # left+middle, or a number
    if word.isdigit(): return Word(word)
    if any(b not in BUTTONS for b in word.split("+")): raise ControlError("The buttons are " + " ".join(BUTTONS))
    return Word(sum(BUTTONS[b] for b in set(word.split("+"))))

# *******************************************************************************************
#
#                                   Images, and the files
#
# *******************************************************************************************

@Command("image","which image is running, and what went wrong if something did")
def ImageCommand(link,storage,words,args):
    name,error = (link.Command("IMAGE").split(" ") + ["",""])[:2]
    print(Text(name) or "None")
    if error: print(Text(error))

@Command("start [file]","start an image that is on the storage, or the same one again","media",(0,1))
def StartCommand(link,storage,words,args):
    if not words: link.Command("RESET")
    else: link.Command("START",Name(words[0]),timeout = 60)

@Command("save","have the image save itself, in snapshot.im. HostFiles.st has to have been filed in","media")
def SaveCommand(link,storage,words,args):
    link.Command("SAVE")

@Command("install [directory]","copy Smalltalk's files to /software/smalltalk-80 on the storage : VirtualImage, Smalltalk-80.sources and HostFiles.st. "
         "They are in build/roms/smalltalk-80 if you don't say","media",(0,1))
def InstallCommand(link,storage,words,args):
    here = os.path.dirname(os.path.abspath(__file__))
    places = [ words[0] if words else os.path.join(here,"../../build/roms/smalltalk-80"),os.path.join(here,"../image"),here ]
    files = []
    for name in FILES:
        found = [ os.path.join(p,name) for p in places if os.path.exists(os.path.join(p,name)) ]
        if not found: raise ControlError("There is no {0} in {1} : see documents/roms.md".format(name,os.path.normpath(places[0])))
        files.append(found[0])
    if not storage.Exists(START_DIRECTORY): storage.MakeDirectory(START_DIRECTORY)
    PutFiles(link,storage,files + [ START_DIRECTORY + "/" ],args)

@Command("clock","tell the board the time : it has no clock")
def ClockCommand(link,storage,words,args):
    now = time.time()
    link.Command("CLOCK","{0:X}".format(int(now + time.localtime(now).tm_gmtoff)))

# *******************************************************************************************
#
#                                         The mouse
#
# *******************************************************************************************

@Command("point [x y] [buttons]","put the pointer at a place on the display, with buttons held : left, middle or right, or red, blue or yellow. "
         "Join them with +. With nothing, where it is","input",(0,3))
def PointCommand(link,storage,words,args):
    if len(words) == 1: raise ControlError("point <x> <y> [buttons]")
    if words: link.Command("MOUSE",Word(words[0]),Word(words[1]),Buttons(words[2] if len(words) > 2 else "none"))
    else: print("{0},{1}. Smalltalk's screen is at {2},{3} and is {4} x {5}".format(*[ int(n,16) for n in link.Command("WHERE").split() ]))

@Command("click <x> <y> [button]","press a button there, and let go of it. It is the left one if you don't say","input",(2,3))
def ClickCommand(link,storage,words,args):
    for button in ("none",words[2] if len(words) > 2 else "left","none"):
        link.Command("MOUSE",Word(words[0]),Word(words[1]),Buttons(button))
        time.sleep(0.15)

@Command("wheel <clicks>","turn the mouse's wheel, where the pointer is","input",(1,1))
def WheelCommand(link,storage,words,args):
    x,y = link.Command("WHERE").split()[:2]
    link.Command("MOUSE",x,y,"0",Word(words[0]))

# *******************************************************************************************
#
#                                     Looking inside it
#
# *******************************************************************************************

@Command("frames","the contexts, from the one that is running : which method each is in, and where","memory")
def FramesCommand(link,storage,words,args):
    ShowItems(Items(link.Command("FRAMES")))

@Command("processes","the process that is running, then those that are ready to","memory")
def ProcessesCommand(link,storage,words,args):
    ShowItems(Items(link.Command("PROCESSES")))

@Command("code [context]","a context's method, as bytecodes. Give its address, all four digits, or which it is of frames, from 0","memory",(0,1))
def CodeCommand(link,storage,words,args):
    reply = link.Command("CODE","{0:X}".format(TheContext(words))).split(" ",1)
    at = int(reply[0],16)
    for offset,text in Items(reply[1] if len(reply) > 1 else ""): print("{0}{1:5}  {2}".format(">" if offset == at else " ",offset,text))

@Command("stack [context]","its receiver, then its temporaries and what is on its stack","memory",(0,1))
def StackCommand(link,storage,words,args):
    ShowItems(Items(link.Command("STACK","{0:X}".format(TheContext(words)))))

@Command("object <address>","an object, and its fields","memory",(1,1))
def ObjectCommand(link,storage,words,args):
    ShowItems(Items(link.Command("OBJECT","{0:X}".format(Address(words[0])))))

@Command("step [n]","pause, and do this many bytecodes","memory",(0,1))
def StepCommand(link,storage,words,args):
    link.Command("STEP",*[ "{0:X}".format(int(w)) for w in words ])
    ShowItems(Items(link.Command("FRAMES"))[:1])

@Command("break [method offset]","stop when it gets there, or not to if it did. With nothing, none of them","memory",(0,2))
def BreakCommand(link,storage,words,args):
    if len(words) == 1: raise ControlError("break <method> <offset>")
    link.Command("BREAK",*([ "{0:X}".format(Address(words[0])),"{0:X}".format(int(words[1])) ] if words else []))

@Command("check","look through all of the memory for anything wrong","memory")
def CheckCommand(link,storage,words,args):
    print(Text(link.Command("CHECK",timeout = 60)) or "Nothing is wrong")

@Command("collect","collect all the garbage now","memory")
def CollectCommand(link,storage,words,args):
    link.Command("COLLECT",timeout = 60)
    MemoryCommand(link,storage,words,args)

@Command("memory","how much the image uses, and what collecting has cost","memory")
def MemoryCommand(link,storage,words,args):
    used,room,objects,most,collections,us = [ int(v,16) for v in link.Command("MEMORY").split() ]
    print("{0}K of {1}K used, {2} objects of {3}".format(used // 512,room // 512,objects,most))
    print("{0} collections, {1:.1f}ms each".format(collections,us / 1000 / max(collections,1)))
