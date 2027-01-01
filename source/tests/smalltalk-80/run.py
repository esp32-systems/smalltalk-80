#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check the machine : with small images of our own, and with Xerox's, if it is here.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py [part of a name]     It needs build/smalltalk-80. The parts are own, bitblt, bad, save, control and xerox.
#                           Only the last needs anything else : VirtualImage, Smalltalk-80.sources, trace2 and trace3, in
#                           build/roms/smalltalk-80. source/scripts/getroms.py gets them. The others' images are made by tiny.py.
#
# *******************************************************************************************
# *******************************************************************************************

import hashlib,os,random,shutil,socket,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE,"../..")
sys.path[:0] = [ HERE,os.path.join(SOURCE,"scripts") ]
import bbcheck
from tiny import Make

BUILD = os.path.abspath(os.path.join(SOURCE,"../build"))
PROGRAM = os.path.join(BUILD,"smalltalk-80")
XEROX = os.path.join(BUILD,"roms/smalltalk-80")
ORIGINAL = "VirtualImage"
ENVIRONMENT = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
WIDTH,HEIGHT = 1280,720
SUM = 5050                                                                      # What tiny.py's images draw
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<62} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else str(why)[-400:]),flush = True)

def Run(directory,*options,frames = 100):                                       # How it ended, what it printed, and its picture
    shot = os.path.join(directory,"shot.ppm")
    if os.path.exists(shot): os.remove(shot)
    out = subprocess.run([PROGRAM,"-headless","-speed","0",*(["-frames",str(frames)] if frames else []),"-screenshot",shot,"-gccheck",*options],
                         stdout = subprocess.PIPE,stderr = subprocess.STDOUT,env = ENVIRONMENT,timeout = 100)
    return out.returncode,out.stdout.decode("latin-1"),Picture(shot)

def Picture(name):
    if not os.path.exists(name): return b""
    with open(name,"rb") as f: return f.read()[-WIDTH * HEIGHT * 3:]

def Pixel(picture,x,y): return tuple(picture[(y * WIDTH + x) * 3:][:3])

def Answer(picture):                                                            # The first word of a tiny image's screen
    return sum((Pixel(picture,WIDTH // 2 - 32 + i,HEIGHT // 2 - 16)[0] == 0) << (15 - i) for i in range(16)) if picture else None

def Hash(name):
    with open(name,"rb") as f: return hashlib.sha256(f.read()).hexdigest()

def Colours(picture): return set(picture[i:i + 3] for i in range(0,len(picture),3))

# *******************************************************************************************
#
#                                     Images of our own
#
# *******************************************************************************************

def Own(directory):
    image = os.path.join(directory,"tiny.im")
    Make(image)
    code,out,picture = Run(directory,"-load",image,"-report",frames = 2000)
    Check("own : it runs, and draws",code == 0 and Answer(picture) == SUM,out)
    Check("own : it collects garbage"," 0 collections" not in out and "collections" in out,out)
    Make(image,"quit")
    code,out,picture = Run(directory,"-load",image)
    Check("own : it quits",code == 0 and "has quit" in out,out)

def BitBlt(directory):
    out = subprocess.run([PROGRAM,"-headless","-bbtest","6000"],stdout = subprocess.PIPE,env = ENVIRONMENT).stdout.decode()
    count = bad = 0
    for case in bbcheck.cases(out.split("\n")):
        count += 1
        bad += case["after"] != bbcheck.reference(case)
    Check("bitblt : 6000 of them, as the book says",count == 6000 and bad == 0,"{0} of {1}".format(bad,count))

def Bad(directory):
    empty = os.path.join(directory,"empty")
    os.mkdir(empty)
    code,out,picture = Run(directory,"-storage",empty)
    Check("bad : with no image it says so, and shows what it needs",code == 1 and "There is no image" in out and len(Colours(picture)) >= 4,out)
    Check("bad : and it isn't a red screen",b"\xA0\0\0" not in Colours(picture))
    good = os.path.join(directory,"good.im")
    Make(good)
    with open(good,"rb") as f: data = f.read()
    image = os.path.join(directory,"bad.im")
    def Try(contents):
        with open(image,"wb") as f: f.write(contents)
        return Run(directory,"-load",image,frames = 20)
    for name,contents in (("nothing in it",b""),("text",b"Smalltalk " * 500),("cut short",data[:1000]),("no table",data[:-400]),("its size is wrong",b"\xFF" + data[1:])):
        code,out,picture = Try(contents)
        Check("bad : " + name,code == 1 and "bad.im" in out and len(picture) > 0,out)
    r = random.Random(80)
    died = []
    for i in range(60):                                                         # It may run, or not. It mustn't crash
        damaged = bytearray(data)
        for j in range(r.choice((1,4,40))): damaged[r.randrange(len(data))] = r.randrange(256)
        code,out,picture = Try(bytes(damaged))
        if code not in (0,1): died.append((i,code))
    Check("bad : 60 that are damaged don't crash it",not died,died)

def Save(directory):
    folder = os.path.join(directory,"save")
    os.mkdir(folder)
    image = os.path.join(folder,ORIGINAL)
    Make(image,"save")
    before = Hash(image)
    code,out,picture = Run(directory,"-load",image)
    Check("save : it goes in snapshot.im",os.path.exists(os.path.join(folder,"snapshot.im")),out)
    Check("save : and the original is as it was",Hash(image) == before)
    code,out,picture = Run(directory,"-storage",folder)
    Check("save : what was saved is started next time","/snapshot.im" in out and Answer(picture) == SUM,out)
    for f in os.listdir(folder): os.remove(os.path.join(folder,f))
    os.mkdir(os.path.join(folder,"smalltalk-80"))
    Make(image)
    code,out,picture = Run(directory,"-storage",folder)
    Check("save : an image at the top is found","Image /VirtualImage" in out,out)
    for f in os.listdir(folder):
        if f.endswith(".cfg"): os.remove(os.path.join(folder,f))
    Make(os.path.join(folder,"smalltalk-80",ORIGINAL))
    code,out,picture = Run(directory,"-storage",folder)
    Check("save : /software/smalltalk-80 is looked in first","Image /software/smalltalk-80/VirtualImage" in out,out)

# *******************************************************************************************
#
#                                control.py, the menu and debugger
#
# *******************************************************************************************

class Running:                                                                  # The program, and control.py to tell it things
    def __init__(self,image):
        with socket.socket() as s: s.bind(("localhost",0));self.port = s.getsockname()[1]
        self.program = subprocess.Popen([PROGRAM,"-headless","-control",str(self.port),"-load",image],env = ENVIRONMENT,
                                        stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
        for i in range(50):
            if "/tiny" in self.Do("image"): break
            time.sleep(0.1)
    def Do(self,*words):
        out = subprocess.run([sys.executable,os.path.join(SOURCE,"scripts/control.py"),"--port","tcp:localhost:{0}".format(self.port),*words],
                             stdout = subprocess.PIPE,stderr = subprocess.STDOUT)
        return out.stdout.decode("latin-1")
    def __enter__(self): return self
    def __exit__(self,*args): self.program.kill();self.program.wait()

def Control(directory):
    folder = os.path.join(directory,"control")
    os.mkdir(folder)
    image = os.path.join(folder,"tiny.im")
    Make(image)
    shot = os.path.join(directory,"control.ppm")
    with Running(image) as r:
        Do = r.Do
        Check("control : which image","/tiny.im" in Do("image"),Do("image"))
        Do("pause");frames = Do("frames")
        Check("control : the contexts","Main>>run" in frames,frames)
        Check("control : the processes","priority 4" in Do("processes"),Do("processes"))
        code = Do("code")
        Check("control : the bytecodes","send mousePoint" in code and "pop into temp 0" in code and ">" in code,code)
        Check("control : its stack",[ l.split()[1] for l in Do("stack").split("\n")[1:3] ] == [ "101",str(SUM) ],Do("stack"))
        Check("control : an object","SmallInteger" in Do("object","000C"),Do("object","000C"))
        Do("step")
        Check("control : a step",Do("code") != code)
        method = next(l.split()[0] for l in Do("object",Do("frames").split()[0]).split("\n") if "CompiledMethod" in l)
        at = next(l.strip("> ").split()[0] for l in Do("code").split("\n") if "send mousePoint" in l)
        Do("break",method,at);Do("resume");time.sleep(0.3)
        here = [ l for l in Do("code").split("\n") if l.startswith(">") ]
        Check("control : a breakpoint","Paused" in Do("status") and "send mousePoint" in "".join(here),(here,Do("status")))
        Do("break");Do("resume")
        Check("control : it goes on","Running" in Do("status"),Do("status"))
        Check("control : the memory","objects of 32768" in Do("memory") and "collections" in Do("collect") and "Nothing" in Do("check"),Do("memory"))
        Do("point","650","370")
        Check("control : the pointer",Do("point").startswith("650,370") and "64 x 32" in Do("point"),Do("point"))
        Check("control : it can't save without HostFiles.st","HostFiles" in Do("save"),Do("save"))
        Do("key","print");time.sleep(0.2);menu = Do("menu")
        Check("control : Print Screen is the menu","Smalltalk-80" in menu and "> Image" in menu and "tiny.im" in menu,menu)
        Do("key","enter");time.sleep(0.2);menu = Do("menu")
        Check("control : its list of images","Images" in menu and "tiny.im" in menu,menu)
        Do("key","esc");Do("key","esc");time.sleep(0.2)
        Check("control : Escape shuts it","It is shut" in Do("menu"),Do("menu"))
        Do("shot",shot)
        Check("control : what was under it is back",Answer(Picture(shot)) == SUM)
        Do("key","scroll");time.sleep(0.3);Do("shot",shot)
        colours = Colours(Picture(shot))
        Check("control : Scroll Lock is the debugger, in its colours",all(c in colours for c in (b"\x00\x00\x44",b"\x00\xFF\x00",b"\x00\xFF\xFF")),sorted(colours)[:9])
        before = Do("code");Do("key","f7");time.sleep(0.2)
        Check("control : its key for a step",Do("code") != before,before)
        Do("key","scroll");time.sleep(0.3);Do("shot",shot)
        Check("control : and out of it",Answer(Picture(shot)) == SUM and "Running" in Do("status"),Do("status"))
        Do("start","/none.im");time.sleep(0.2);menu = Do("menu")
        Check("control : an image that isn't there","isn't there" in menu,menu)
        Do("start","/tiny.im");time.sleep(0.2)
        Check("control : start it again","/tiny.im" in Do("image") and "It is shut" in Do("menu"),Do("image"))

# *******************************************************************************************
#
#                                        Xerox's image
#
# *******************************************************************************************

def Lines(text): return [ l.strip() for l in text.replace("\r","\n").split("\n") if l.strip() ]

def Traces(directory,image):                                                    # Theirs has the names of the bytecodes too
    for name,option,count in (("trace3","-trace","1982"),("trace2","-trace2","499")):
        if not os.path.exists(os.path.join(XEROX,name)): continue
        with open(os.path.join(XEROX,name),"rb") as f: wanted = Lines(f.read().decode("latin-1"))[1:]
        wanted = [ l.split(">")[0] + ">" if l.startswith("Bytecode <") else l for l in wanted ]
        out = subprocess.run([PROGRAM,"-headless","-load",image,option,count],stdout = subprocess.PIPE,env = ENVIRONMENT).stdout.decode("latin-1")
        got = Lines(out)
        start = got.index(wanted[0])
        got = got[start:start + len(wanted)]
        differ = [ (i,g,w) for i,(g,w) in enumerate(zip(got,wanted)) if g != w ]
        Check("xerox : its {0}, all {1} lines".format(name,len(wanted)),len(got) == len(wanted) and not differ,differ[:2])

HOST_FILES = "String class compile: 'fromHostFile: aName <primitive: 158> ^nil' classified: 'host files'. " \
             "(ReadWriteStream with: (String perform: #fromHostFile: with: 'HostFiles.st')) reset; fileIn"
FIRST = "| f | f _ FileStream fileNamed: 'one.txt'. f nextPutAll: ((1 to: 100) inject: 0 into: [:a :b | a + b]) printString , ' ' , " \
        "100 factorial printString size printString , ' ' , ((1/3) + (1/6)) printString , ' ' , (2 raisedTo: 0.5) printString , ' ' , " \
        "((Integer sourceCodeAt: #even) size > 20) printString. f close. Integer compile: 'answerTest ^self * 2' classified: 'testing'"
SPOIL = "| f | f _ FileStream fileNamed: 'VirtualImage'. f nextPutAll: 'Spoilt'. f close"
AGAIN = "| f | f _ FileStream fileNamed: 'two.txt'. f nextPutAll: 21 answerTest printString. f close"

def DoIt(text,first = False):                                                   # Type it in the workspace, and do it
    return """type {0}\\e
wait 5000
move 450 120
wait 200
press yellow
wait 800
{1}release
wait 5000
""".format(text,"move 450 94\nwait 400\n" if first else "")

START = "wait 3000\nmove 450 120\npress red\nwait 200\nrelease\nwait 1000\npress red\nwait 200\nrelease\nwait 500\n"

def Script(directory,text,*options):
    name = os.path.join(directory,"script.txt")
    with open(name,"w") as f: f.write(text + "quit\n")
    return Run(directory,"-script",name,*options,frames = 0)

def Read(name):
    if not os.path.exists(name): return "It isn't there"
    with open(name,"rb") as f: return f.read().decode("latin-1")

def IsBig(picture): return len(set(Pixel(picture,x,700) for x in range(1000,1010))) == 2    # Smalltalk's grey, not the border

def Xerox(directory):
    folder = os.path.join(directory,"xerox")
    os.mkdir(folder)
    image = os.path.join(folder,ORIGINAL)
    shutil.copyfile(os.path.join(XEROX,ORIGINAL),image)
    for source in (os.path.join(XEROX,"Smalltalk-80.sources"),os.path.join(SOURCE,"image/HostFiles.st")): shutil.copy(source,folder)
    before = Hash(image)
    Traces(directory,image)
    #
    #       The middle button : itself, Shift and the left one, and the wheel.
    #
    pictures = []
    for down,up in (("press blue\n","release\n"),("shift down\nwait 200\npress red\nwait 300\nshift up\n","release\n"),("wheel 1\n","wheel 1\n")):
        shots = [ os.path.join(directory,"menu{0}.ppm".format(i)) for i in range(2) ]
        Script(directory,"wait 4000\nmove 300 200\nwait 500\n{0}wait 1500\nshot {1}\nmove 600 460\nwait 500\n{2}wait 1200\nshot {3}\n".format(down,shots[0],up,shots[1]),"-load",image)
        pictures.append([ Picture(s) for s in shots ])
    Check("xerox : the middle button shows the window's menu",pictures[0][0] != pictures[0][1])
    Check("xerox : Shift and the left button is the same",pictures[1] == pictures[0])
    Check("xerox : and so is the wheel",pictures[2] == pictures[0])
    #
    #       Files, a bigger screen, then save by the emulator's menu.
    #
    one,two = [ os.path.join(folder,n) for n in ("one.txt","two.txt") ]
    code,out,picture = Script(directory,START + DoIt(HOST_FILES,True) + DoIt(FIRST) + DoIt("DisplayScreen displayExtent: 1280@720") +
                              "key sysrq\nkey down\nkey enter\nwait 6000\n","-load",image)
    Check("xerox : it works things out, and writes a file",Read(one).startswith("5050 158 (1/2) 1.4142") and Read(one).endswith("true"),Read(one))
    Check("xerox : changes are written down","answerTest" in Read(os.path.join(folder,"Smalltalk-80.changes")))
    Check("xerox : a screen of 1280 x 720",IsBig(picture))
    Check("xerox : it saves itself in snapshot.im",os.path.exists(os.path.join(folder,"snapshot.im")),out)
    code,out,again = Script(directory,START + DoIt(AGAIN) + DoIt(SPOIL),"-storage",folder)
    Check("xerox : what was saved starts, with what was made in it","/snapshot.im" in out and Read(two) == "42",Read(two) + out)
    Check("xerox : and its screen is still 1280 x 720",IsBig(again))
    Check("xerox : the original is as it was, though it was written to",Hash(image) == before)

PARTS = [ ("own",Own),("bitblt",BitBlt),("bad",Bad),("save",Save),("control",Control),("xerox",Xerox) ]

def Main():
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    if not os.path.exists(PROGRAM): sys.exit("Build it first : make -C source/smalltalk-80 emulator")
    for name,part in PARTS:
        if only not in name: continue
        if name == "xerox" and not os.path.exists(os.path.join(XEROX,ORIGINAL)):
            print("(Xerox's image isn't in build/roms/smalltalk-80, so the rest is left out.)")
            continue
        with tempfile.TemporaryDirectory(dir = BUILD) as directory: part(directory)
    print("All right" if wrong == 0 else "{0} wrong".format(wrong))
    sys.exit(1 if wrong else 0)

if __name__ == "__main__": Main()
