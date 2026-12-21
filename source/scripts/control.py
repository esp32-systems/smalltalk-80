#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      control.py
#       Purpose :   Control the Smalltalk-80 VM (on the board, or the runtime) from the PC.
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       From the C65 emulator's control.py (its disk image, CPU and memory commands removed).
#
#       It talks to the control part (library/control) over the board's USB-C port, or the
#       runtime's TCP port (make run ARGS=-control). The board's log is off while it does.
#
#       Files on the storage (SD card) can be listed, copied, renamed and deleted ; the Xerox
#       image and sources installed ; text typed ; the screen saved ; the VM reset, paused
#       and resumed.
#
#       Run with no arguments, or -h, for the commands. Needs pyserial for the board.
#
# *******************************************************************************************
# *******************************************************************************************

import argparse,os,re,socket,sys,time

DEFAULT_PORT = "COM3" if os.name == "nt" else "/dev/ttyACM0"
RUNTIME_PORT = "tcp:localhost:6565"
CHUNK = 4096                                                                    # Bytes a command carries

class ControlError(Exception):
    pass

# *******************************************************************************************
#
#                               The link to the board or runtime
#
# *******************************************************************************************

class Link:
    def __init__(self,port,verbose = False):
        self.verbose = verbose
        self.buffer = b""
        if port.startswith("tcp:"):
            host,number = port[4:].rsplit(":",1)
            try:
                self.socket = socket.create_connection((host,int(number)),timeout = 5)
            except OSError as e:
                raise ControlError("Can't connect to {0} : is the runtime running with -control ? ({1})".format(port,e))
            self.socket.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            self.serial = None
        else:
            try:
                import serial
            except ImportError:
                raise ControlError("pyserial is needed for the board : pip install pyserial")
            try:
                self.serial = serial.Serial(port,115200,timeout = 0.1)
            except serial.SerialException as e:
                raise ControlError("Can't open {0} ({1})".format(port,e))
            self.socket = None
        self._Start()

    def _Send(self,data):
        if self.socket is not None:
            self.socket.sendall(data)
        else:
            self.serial.write(data)

    def _Receive(self):
        if self.socket is not None:
            self.socket.settimeout(0.1)
            try:
                data = self.socket.recv(65536)
                if data == b"":
                    raise ControlError("The connection was closed")
                return data
            except socket.timeout:
                return b""
        return self.serial.read(max(1,self.serial.in_waiting))

    def _ReadLine(self,timeout):
        end = time.time() + timeout
        while b"\n" not in self.buffer:
            if time.time() > end:
                raise ControlError("No reply")
            self.buffer += self._Receive()
        line,self.buffer = self.buffer.split(b"\n",1)
        return line.decode("latin-1").strip()

    #
    #       Start : HELLO, until it is answered, skipping any log text before it.
    #
    def _Start(self):
        for attempt in range(5):
            self._Send(b"\nHELLO\n")
            end = time.time() + 2
            while time.time() < end:
                try:
                    line = self._ReadLine(end - time.time())
                except ControlError:
                    break
                if line.startswith("OK STCONTROL"):
                    time.sleep(0.05)                                            # Anything after it : discard.
                    self.buffer = b""
                    self._Receive()
                    try:                                                        # The board's clock : local time
                        now = int(time.time()) + time.localtime().tm_gmtoff
                        self.Command("CLOCK","{0:X}".format(now))
                    except ControlError:                                        # (Firmware without CLOCK.)
                        pass
                    return
        raise ControlError("The VM does not answer : is it running (the board, or the runtime with -control) ?")

    #
    #       Send a command, return the reply after OK (or raise its error).
    #
    def Command(self,*words,timeout = 10):
        text = " ".join(str(w) for w in words)
        if self.verbose:
            print(">",text[:100],file = sys.stderr)
        self._Send(text.encode("latin-1") + b"\n")
        reply = self._ReadLine(timeout)
        if self.verbose:
            print("<",reply[:100],file = sys.stderr)
        if reply.startswith("ERR"):
            raise ControlError("{0} : {1}".format(words[0],reply[4:]))
        if not reply.startswith("OK"):
            raise ControlError("{0} : strange reply {1}".format(words[0],reply[:40]))
        return reply[3:]

    def Close(self):
        try:
            self.Command("BYE",timeout = 2)
        except Exception:
            pass
        if self.socket is not None:
            self.socket.close()
        else:
            self.serial.close()

def Hex(data):
    return data.hex().upper() if len(data) > 0 else ""

def Name(name):
    return Hex(name.encode("latin-1"))

# *******************************************************************************************
#
#                                   Files on the storage
#
# *******************************************************************************************

class Storage:
    def __init__(self,link):
        self.link = link

    def List(self,directory = "/"):
        reply = self.link.Command("DIR",Name(directory) or "2F")
        entries = []
        for item in reply.split(",") if reply != "" else []:
            kind,size,name = item.split(":",2)
            name = bytes.fromhex(name).decode("latin-1")
            if name not in (".",".."):
                entries.append((name,kind == "D",int(size,16)))
        return sorted(entries,key = lambda e: (not e[1],e[0].lower()))

    def Read(self,name,offset,count):
        return bytes.fromhex(self.link.Command("READ",Name(name),"{0:X}".format(offset),"{0:X}".format(count)))

    def ReadAll(self,name,progress = None):
        data = b""
        while True:
            part = self.Read(name,len(data),CHUNK)
            data += part
            if progress:
                progress(len(data))
            if len(part) < CHUNK:
                return data

    def Write(self,name,offset,data):
        self.link.Command("WRITE",Name(name),"{0:X}".format(offset),Hex(data))

    def WriteAll(self,name,data,progress = None):
        self.link.Command("CREATE",Name(name))
        for offset in range(0,len(data),CHUNK):
            self.Write(name,offset,data[offset:offset+CHUNK])
            if progress:
                progress(offset + len(data[offset:offset+CHUNK]))

    def Delete(self,name):
        self.link.Command("DELETE",Name(name))

    def Rename(self,old,new):
        self.link.Command("RENAME",Name(old),Name(new))

    def MakeDirectory(self,name):
        self.link.Command("MKDIR",Name(name))

    def Exists(self,name):
        directory,_,leaf = name.rstrip("/").rpartition("/")
        return any(e[0] == leaf for e in self.List(directory or "/"))

# *******************************************************************************************
#
#                                           Commands
#
# *******************************************************************************************

XEROX = os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","..","..","smalltalk-sources","xerox-image")
INSTALL = ["VirtualImage","Smalltalk-80.sources"]
HOSTFILES = os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","smalltalk","HostFiles.st")

def Progress(name,total):
    if total < CHUNK * 4 or not sys.stderr.isatty():
        return None
    def show(done):
        print("\r{0} : {1}%".format(name,done * 100 // max(1,total)),end = "",file = sys.stderr)
        if done >= total:
            print(file = sys.stderr)
    return show

def Put(storage,local,name):
    data = open(local,"rb").read()
    start = time.time()
    storage.WriteAll(name,data,Progress(name,len(data)))
    back = storage.Read(name,max(0,len(data) - CHUNK),CHUNK)                    # Check the end arrived
    if back != data[max(0,len(data) - CHUNK):]:
        raise ControlError("{0} : what was written does not read back the same".format(name))
    print("{0} : {1} bytes, {2:.1f}s".format(name,len(data),time.time() - start))

def Status(link):
    values = link.Command("STATUS").split()
    return { "paused":values[0] == "1","typing":values[1] == "1","running":values[2] == "1" }

def Main():
    parser = argparse.ArgumentParser(description = "Control the Smalltalk-80 VM, on the board or in the runtime.",
        formatter_class = argparse.RawDescriptionHelpFormatter,
        epilog = """commands:
  ls [dir]                      list the storage (SD card)
  get <file> [local]            copy a file from the storage
  put <local> [file]            copy a file to the storage
  rm <file>                     delete a file, or an empty directory
  mv <old> <new>                rename a file
  mkdir <dir>                   make a directory

  install [dir]                 copy VirtualImage and Smalltalk-80.sources (from the Xerox
                                directory, default smalltalk-sources/xerox-image) and
                                HostFiles.st to the storage, then reset so the image is loaded
  type <text>                   type text into the image (\\n is return)
  shot [local]                  the display, as a PPM file (default shot.ppm)
  status                        paused, typing, image running
  reset                         load the image again and start it
  pause / resume                stop and start the interpreter

  mouse <x> <y> [red|yellow|blue]  move the pointer, holding a button (or none)
  click <x> <y> [red|yellow|blue]  move, press, release (default red)
  key <sysrq|up|down|s|r|enter|esc>  a key for the system menu

  context                       the debugger : the active context chain, with the stack
  processes                     the active process, and those ready to run
  step [n]                      run n bytecodes (default 1) then show the context ;
                                pause first""")
    parser.add_argument("--port",help = "the board's port (default {0}), or tcp:host:port".format(DEFAULT_PORT))
    parser.add_argument("-r","--runtime",action = "store_true",help = "the runtime, at " + RUNTIME_PORT)
    parser.add_argument("-v","--verbose",action = "store_true",help = "show the commands sent")
    parser.add_argument("command",nargs = argparse.REMAINDER)
    args = parser.parse_args()
    if not args.command:
        parser.print_help()
        return 0
    port = args.port or (RUNTIME_PORT if args.runtime else DEFAULT_PORT)
    link = Link(port,args.verbose)
    try:
        Run(link,args.command)
    finally:
        link.Close()
    return 0

def Need(words,low,high,usage):
    if not low <= len(words) <= high:
        raise ControlError("usage : " + usage)

def Run(link,words):
    command,words = words[0].lower(),words[1:]
    storage = Storage(link)
    if command == "ls":
        Need(words,0,1,"ls [dir]")
        for name,isDirectory,size in storage.List(words[0] if words else "/"):
            print("{0:>10}  {1}".format("<DIR>" if isDirectory else size,name + ("/" if isDirectory else "")))
    elif command == "get":
        Need(words,1,2,"get <file> [local]")
        local = words[1] if len(words) > 1 else os.path.basename(words[0])
        data = storage.ReadAll(words[0],Progress(words[0],1 << 30))
        open(local,"wb").write(data)
        print("{0} : {1} bytes".format(local,len(data)))
    elif command == "put":
        Need(words,1,2,"put <local> [file]")
        Put(storage,words[0],words[1] if len(words) > 1 else os.path.basename(words[0]))
    elif command == "install":
        Need(words,0,1,"install [dir]")
        directory = words[0] if words else XEROX
        for name in INSTALL:
            local = os.path.join(directory,name)
            if not os.path.exists(local):
                raise ControlError("{0} is not there".format(local))
        link.Command("PAUSE")                                                   # The image is not using them
        for name in INSTALL:
            Put(storage,os.path.join(directory,name),name)
        Put(storage,HOSTFILES,"HostFiles.st")                                   # (Filed in once : hardware.md)
        if storage.Exists("lastimage"):                                         # Start from the new image
            storage.Delete("lastimage")
        link.Command("RESET")
        link.Command("RESUME")
        print("Installed ; the VM is loading the image")
    elif command == "rm":
        Need(words,1,1,"rm <file>")
        storage.Delete(words[0])
    elif command == "mv":
        Need(words,2,2,"mv <old> <new>")
        storage.Rename(words[0],words[1])
    elif command == "mkdir":
        Need(words,1,1,"mkdir <dir>")
        storage.MakeDirectory(words[0])
    elif command == "type":
        Need(words,1,999,"type <text>")
        data = " ".join(words).encode("latin-1")
        for start in range(0,len(data),200):
            link.Command("TYPE",Hex(data[start:start+200]))
            end = time.time() + 30
            while Status(link)["typing"]:
                if time.time() > end:
                    raise ControlError("Typing took too long")
                time.sleep(0.05)
    elif command == "shot":
        Need(words,0,1,"shot [local]")
        local = words[0] if words else "shot.ppm"
        link.Command("SHOT",Name("shot.ppm"))
        data = storage.ReadAll("shot.ppm")
        storage.Delete("shot.ppm")
        open(local,"wb").write(data)
        print("{0} : {1} bytes".format(local,len(data)))
    elif command == "status":
        s = Status(link)
        print("image {0}, {1}{2}".format("running" if s["running"] else "not running",
                                        "paused" if s["paused"] else "not paused",", typing" if s["typing"] else ""))
    elif command in ("mouse","click"):
        Need(words,2,3,command + " <x> <y> [red|yellow|blue]")
        bits = { "red":1,"yellow":4,"blue":2,"none":0 }
        button = bits[words[2]] if len(words) > 2 else (1 if command == "click" else 0)
        x,y = int(words[0]),int(words[1])
        if command == "click":
            link.Command("MOUSE","{0:X}".format(x),"{0:X}".format(y),"0")
            time.sleep(0.3)
        link.Command("MOUSE","{0:X}".format(x),"{0:X}".format(y),"{0:X}".format(button))
        if command == "click":
            time.sleep(0.3)
            link.Command("MOUSE","{0:X}".format(x),"{0:X}".format(y),"0")
    elif command == "key":
        Need(words,1,1,"key <name>")
        codes = { "sysrq":0x46,"up":0x52,"down":0x51,"s":0x16,"r":0x15,"enter":0x28,"esc":0x29 }
        link.Command("KEY","{0:X}".format(codes[words[0]]))
    elif command == "context":
        print(bytes.fromhex(link.Command("CONTEXT")).decode("latin-1"),end = "")
    elif command == "processes":
        print(bytes.fromhex(link.Command("PROCESSES")).decode("latin-1"),end = "")
    elif command == "step":
        Need(words,0,1,"step [n]")
        if not Status(link)["paused"]:
            raise ControlError("pause first")
        link.Command("STEP","{0:X}".format(int(words[0]) if words else 1))
        print(bytes.fromhex(link.Command("CONTEXT")).decode("latin-1"),end = "")
    elif command == "reset":
        link.Command("RESET")
    elif command == "pause":
        link.Command("PAUSE")
    elif command == "resume":
        link.Command("RESUME")
    else:
        raise ControlError("Unknown command {0} (-h for the commands)".format(command))

if __name__ == "__main__":
    try:
        sys.exit(Main())
    except ControlError as e:
        print("Error :",e,file = sys.stderr)
        sys.exit(1)
    except (FileNotFoundError,PermissionError) as e:
        print("Error :",e,file = sys.stderr)
        sys.exit(1)
