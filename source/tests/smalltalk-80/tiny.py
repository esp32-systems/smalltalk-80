#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      tiny.py
#       Purpose :   Make a small image of our own, for tests that need nothing of Xerox's.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       It has one process, in Main>>run, with the few classes that needs. run adds up 1 to 100, puts the
#       answer in the first word of the screen's bitmap, and shows it. Then, as it was asked to, it saves the image,
#       quits, or goes on for ever, asking where the mouse is and making Points, so that there is garbage.
#       documents/development/image-format.md, and vm.md, say what everything is.
#
# *******************************************************************************************
# *******************************************************************************************

import struct,sys

NIL,FALSE,TRUE,SCHEDULER,SMALLINTEGER,STRING,ARRAY,SMALLTALK,FLOAT,METHODCONTEXT,BLOCKCONTEXT,POINT,LARGE,BITMAP,MESSAGE,METHOD = \
    2,4,6,8,0xC,0xE,0x10,0x12,0x14,0x16,0x18,0x1A,0x1C,0x1E,0x20,0x22
SEMAPHORE,CHARACTER,DOESNOTUNDERSTAND,CANNOTRETURN,SELECTORS,CHARACTERS,MUSTBEBOOLEAN,SYMBOL,METACLASS = 0x26,0x28,0x2A,0x2C,0x30,0x32,0x34,0x38,0x3C
FIRST_FREE = 0x40
POINTERS,WORDS,INDEXABLE = 0x4000,0x2000,0x1000                                 # What a class says of its instances
WIDTH,HEIGHT = 64,32                                                            # The screen

def Int(n): return ((n << 1) | 1) & 0xFFFF

class Tiny:
    def __init__(self):
        self.objects = {}                                                       # Its OOP : [ class, words, has it pointers, is it an odd length ]
        self.next = FIRST_FREE

    def Add(self,cls,words,pointers = True,odd = False,oop = None):
        if oop is None: oop = self.next;self.next += 2
        self.objects[oop] = [ cls,list(words),pointers,odd ]
        return oop

    def Text(self,text,oop = None):
        data = text.encode("latin-1")
        padded = data + b"\0" * (len(data) & 1)
        return self.Add(SYMBOL,struct.unpack(">{0}H".format(len(padded) // 2),padded),False,len(data) & 1 != 0,oop)

    def Class(self,name,fields,kind,oop = None,methods = {}):
        size = 4
        while size < len(methods) * 2: size *= 2
        selectors,code = [ NIL ] * size,[ NIL ] * size
        for selector,method in methods.items():
            at = (selector >> 1) & (size - 1)
            while selectors[at] != NIL: at = (at + 1) % size
            selectors[at],code[at] = selector,method
        dictionary = self.Add(ARRAY,[ Int(len(methods)),self.Add(ARRAY,code) ] + selectors)
        meta = self.Add(METACLASS,[ NIL ] * 7)
        oop = self.Add(meta,[ NIL,dictionary,Int(kind | fields),NIL,NIL,NIL,self.Text(name) ],oop = oop)
        self.objects[meta][1][1] = dictionary
        self.objects[meta][1][6] = oop
        return oop

    def Method(self,code,literals = [],arguments = 0,temporaries = 0,primitive = 0):
        literals = list(literals)
        if primitive: literals += [ Int((arguments << 8) | primitive),NIL ]
        flag = 7 if primitive else arguments
        words = [ Int((flag << 12) | ((temporaries + arguments) << 7) | (1 << 6) | len(literals)) ] + literals
        code = bytes(code) + b"\0\0\0"                                           # (Where the source is : there is none)
        words += struct.unpack(">{0}H".format((len(code) + 1) // 2),code + b"\0" * (len(code) & 1))
        return self.Add(METHOD,words,False,len(code) & 1 != 0)

    def Save(self,name):
        space,table = [],bytearray(b"\0\x20\0\0" * (max(self.objects) // 2 + 1))  # 0x20 : it is free
        for oop,(cls,words,pointers,odd) in self.objects.items():
            at = len(space)
            struct.pack_into(">BBH",table,oop * 2,1,(0x40 if pointers else 0) | (0x80 if odd else 0) | (at >> 16),at & 0xFFFF)
            space += [ len(words) + 2,cls ] + words
        data = struct.pack(">II",len(space),len(table) // 2).ljust(512,b"\0") + struct.pack(">{0}H".format(len(space)),*space)
        data += b"\0" * (-len(data) % 512) + table
        with open(name,"wb") as f: f.write(data)

def Make(name,then = "wait"):
    t = Tiny()
    for oop in (NIL,FALSE,TRUE): t.Add(ARRAY,[],oop = oop)
    for oop,text in ((DOESNOTUNDERSTAND,"doesNotUnderstand:"),(CANNOTRETURN,"cannotReturn:"),(MUSTBEBOOLEAN,"mustBeBoolean")): t.Text(text,oop)
    t.Add(ARRAY,[ NIL ] * 64,oop = SELECTORS)
    t.Add(ARRAY,[],oop = CHARACTERS)
    atPut,show,mouse,save,quit,run = [ t.Text(s) for s in ("at:put:","beDisplay","mousePoint","save","quit","run") ]
    kinds = [ (SMALLINTEGER,"SmallInteger",0,0),(STRING,"String",0,INDEXABLE),(ARRAY,"Array",0,POINTERS | INDEXABLE),(FLOAT,"Float",0,WORDS | INDEXABLE),
              (METHODCONTEXT,"MethodContext",6,POINTERS | INDEXABLE),(BLOCKCONTEXT,"BlockContext",6,POINTERS | INDEXABLE),(POINT,"Point",2,POINTERS),
              (LARGE,"LargePositiveInteger",0,INDEXABLE),(MESSAGE,"Message",2,POINTERS),(METHOD,"CompiledMethod",0,INDEXABLE),
              (SEMAPHORE,"Semaphore",3,POINTERS),(CHARACTER,"Character",1,POINTERS),(SYMBOL,"Symbol",0,INDEXABLE),(METACLASS,"Metaclass",7,POINTERS) ]
    for oop,text,fields,kind in kinds: t.Class(text,fields,kind,oop)
    t.Class("DisplayBitmap",0,WORDS | INDEXABLE,BITMAP,{ atPut:t.Method([ 120 ],arguments = 2,primitive = 61) })
    form = t.Class("Form",3,POINTERS,methods = { show:t.Method([ 120 ],primitive = 102) })
    bits = t.Add(BITMAP,[ 0 ] * (WIDTH // 16 * HEIGHT),False)
    display = t.Add(form,[ bits,Int(WIDTH),Int(HEIGHT) ])
    #
    #       Temporary 0 counts, and 1 is the sum.
    #
    code = [ 118,104, 117,105 ]                                                 # i := 1. sum := 0
    code += [ 16,32,180,172,10, 17,16,176,105, 16,118,176,104, 160 + 3,256 - 15 ]  # [ i <= 100 ] whileTrue: [ sum := sum + i. i := i + 1 ]
    if then == "save": code += [ 112,0xD0 + 6,135 ]                             # (What is saved goes on from here, so it draws)
    code += [ 33,118,17,0xF0 + 2,135, 35,0xD0 + 4,135 ]                         # bits at: 1 put: sum. display beDisplay
    if then == "quit": code += [ 112,0xD0 + 7,135 ]
    code += [ 112,0xD0 + 5,135, 16,17,187,135, 160 + 3,256 - 9 ]                # [ self mousePoint. i @ sum ] repeat
    main = t.Method(code,[ Int(100),bits,atPut,display,show,mouse,save,quit ],temporaries = 2)
    cls = t.Class("Main",0,POINTERS,methods = { run:main,mouse:t.Method([ 120 ],primitive = 90),save:t.Method([ 120 ],primitive = 97),quit:t.Method([ 120 ],primitive = 113) })
    start = 9 * 2 + 1                                                           # Its first bytecode, after the header and 8 literals
    context = t.Add(METHODCONTEXT,[ NIL,Int(start),Int(2),main,NIL,t.Add(cls,[]) ] + [ NIL ] * 12)
    process = t.Add(t.Class("Process",4,POINTERS),[ NIL,context,Int(4),NIL ])
    lists = t.Add(ARRAY,[ t.Add(ARRAY,[ NIL,NIL ]) for i in range(8) ])
    t.Add(ARRAY,[ t.Text("Processor"),t.Add(ARRAY,[ lists,process ]) ],oop = SCHEDULER)
    t.Add(ARRAY,[ t.Text("Smalltalk"),t.Add(ARRAY,[ Int(0),NIL,NIL,NIL,NIL ]) ],oop = SMALLTALK)
    t.Save(name)

if __name__ == "__main__": Make(sys.argv[1],*sys.argv[2:])
