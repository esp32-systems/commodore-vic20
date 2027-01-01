# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Use the emulator as a person would : the menu, starting files, and what is kept.
#       Date :      1st January 2027
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py [program]        It needs the VIC-20's ROMs, in build/roms. Its programs are made here.
#
# *******************************************************************************************
# *******************************************************************************************

import os,shutil,subprocess,sys,tempfile,time
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"..","..","scripts"))
sys.dont_write_bytecode = True
import control

BUILD = os.path.join(HERE,"..","..","..","build")
ROMS = os.path.join(BUILD,"roms","commodore-vic20")
PORT = 18090
ESC,ENTER,UP,DOWN,RIGHT,F11 = "29","28","52","51","4F","44"
QUIET = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
failed = []

def Check(name,ok,why = ""):
    print("{0:5} {1}{2}".format("ok" if ok else "WRONG",name,"" if ok else " : " + str(why)))
    if not ok: failed.append(name)

#
#       10 PRINT FRE(0) and 20 GOTO 20, for a start of BASIC. The links between lines are made when it is loaded.
#
def Program(address):
    return bytes([ address & 255,address >> 8,1,1,10,0,0x99,0xB8 ]) + b"(0)\0" + bytes([ 1,1,20,0,0x89 ]) + b"20\0\0\0"

def MakeCard(card):
    for name,address in { "a.prg":0x1001,"b.prg":0x0401,"c.prg":0x1201 }.items(): open(os.path.join(card,name),"wb").write(Program(address))
    cartridge = bytearray(0x2000)                                               # It only stops, with its own address in $1E00.
    cartridge[:9] = bytes([ 9,0xA0,9,0xA0 ]) + b"A0\xC3\xC2\xCD"
    cartridge[9:17] = bytes([ 0xA9,0xA0,0x8D,0x00,0x1E,0x4C,0x0E,0xA0 ])
    open(os.path.join(card,"d.bin"),"wb").write(cartridge)
    low = bytearray(0x2000);low[0x10] = 0x5A                                    # 16K in one file : 8K for $2000, and then that, which starts
    open(os.path.join(card,"f [2000].crt"),"wb").write(low + cartridge)
    open(os.path.join(card,"g [16k].prg"),"wb").write(Program(0x1201))
    open(os.path.join(card,"h [8k][use memory-settings block 1,5].prg"),"wb").write(Program(0x1201))
    open(os.path.join(card,"e.prg"),"wb").write(bytes([ 0,0x20,0xA9,0x2A,0x8D,0,0x21,0xAD,0,0x21,0x8D,0xFF,0x1D,0x4C,0x0B,0x20 ])) # It keeps $2A in $2100

class Emulator:
    def __init__(self,program,card,*options):
        self.process = subprocess.Popen([ program,"-headless","-storage",card,"-speed","0","-control",str(PORT),*options ],env = QUIET,
                                        stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,stdin = subprocess.DEVNULL)
        for i in range(50):
            time.sleep(0.1)
            try: self.link = control.Link("tcp:localhost:{0}".format(PORT));break
            except control.ControlError: pass
        time.sleep(1)
    def __enter__(self): return self
    def __exit__(self,*args): self.process.kill();self.process.wait()
    def Key(self,*codes,held = 0.06):
        for code in codes:
            self.link.Command("KEYS","01" if code == F11 else "00",code);time.sleep(held) # Ctrl-F11
            self.link.Command("KEYS","00");time.sleep(0.06)
    def Menu(self,down,*codes): self.Key(F11,*[ DOWN ] * down,*codes)
    def Peek(self,address): return int(self.link.Command("PEEK","{0:X}".format(address),"1"),16)
    def Screen(self): return " ".join(control.ScreenLines(self.link))
    def Free(self): return int(([ w for w in self.Screen().split("BYTES FREE")[0].split() if w.isdigit() ] or [ "0" ])[-1])
    def IsRunning(self): return "BREAK" not in self.Screen() and self.Screen().rstrip()[-6:] != "READY."
    def Start(self,letter):                                                     # From the menu. Its first letter finds it
        self.Menu(1,ENTER,"{0:02X}".format(4 + ord(letter) - ord("a")),ENTER);time.sleep(1.5)

def Main():
    program = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(BUILD,"vic20"))
    if not os.path.isdir(ROMS): print("It needs the ROMs, in build/roms/commodore-vic20");return 1
    with tempfile.TemporaryDirectory() as card:
        MakeCard(card)
        with Emulator(program,card) as e:
            e.Menu(4,RIGHT,RIGHT,UP,UP,UP,UP,ENTER);time.sleep(1)
            Check("The menu adds 8K",e.Free() == 11775,e.Screen())
            e.Start("a")
            Check("A program for no more memory has none",e.Free() == 3583 and e.IsRunning(),e.Screen())
            e.Key(F11);e.Key(ESC,held = 0.2);time.sleep(0.3)
            Check("Escape closes the menu, and doesn't stop the program",e.link.Command("STATUS")[0] == "0" and e.IsRunning(),e.Screen())
            e.Menu(4,RIGHT,ESC);e.Start("a")
            Check("It starts again with what the menu added since",e.Free() == 6655,e.Screen())
            e.Start("c")
            Check("Another has what it needs",e.Free() == 28159,e.Screen())
            e.Start("e")
            Check("One for $2000 has memory there",e.Peek(0x2100) == 0x2A and e.Peek(0x1DFF) == 0x2A,e.Peek(0x2100))
            e.Start("g")
            Check("[16k] in a name is 16K",e.Free() == 19967,e.Screen())
            e.Start("h");e.link.Command("POKE","A100","5A")
            Check("[8k] is 8K, and block 5 is there if it says so",e.Free() == 11775 and e.Peek(0xA100) == 0x5A,e.Screen())
            e.Start("f")
            Check("A 16K cartridge for $2000 has its second half at $A000",e.Peek(0x1E00) == 0xA0 and e.Peek(0x2010) == 0x5A,e.Peek(0x1E00))
            e.Start("d")
            Check("A .bin is a cartridge",e.Peek(0x1E00) == 0xA0,e.Peek(0x1E00))
        with Emulator(program,card) as e:
            Check("It is in the next time too, with no memory added",e.Peek(0x1E00) == 0xA0 and e.link.Command("MEMORY") == "0",e.link.Command("MEMORY"))
            e.Menu(5,ENTER,ENTER);time.sleep(1)
            Check("Without it, the menu's memory is back",e.Free() == 6655,e.Screen())
        with Emulator(program,card) as e:
            Check("and is kept, whatever games had",e.Free() == 6655,e.Screen())
            for code in ("31","64","32"): e.Key(code)
            Check("Each key that is \\ or # somewhere is +",e.Screen().rstrip().endswith("+++"),e.Screen())
        with Emulator(program,card,"-cart","d.bin") as e:
            try: e.Menu(5,ENTER);time.sleep(0.3)
            except (control.ControlError,OSError): time.sleep(0.5)
            Check("The list of cartridges opens after -cart with no /",e.process.poll() is None,"it has stopped")
    with tempfile.TemporaryDirectory() as home:                                 # Only what it can't do without
        shutil.copy(program,home);shutil.copytree(ROMS,os.path.join(home,"roms","commodore-vic20"))
        for name in ("kernal.901486-06.bin","dos1541-325302-01+901229-05.bin"): os.remove(os.path.join(home,"roms","commodore-vic20",name))
        os.mkdir(os.path.join(home,"card"))
        def Run(*options): return subprocess.run([ os.path.join(home,os.path.basename(program)),"-headless","-storage",os.path.join(home,"card"),"-speed","0","-frames","100",*options ],
                                                 env = QUIET,stdin = subprocess.DEVNULL,capture_output = True,text = True,timeout = 60)
        r = Run()
        Check("It starts without the NTSC KERNAL and the 1541's ROM",r.returncode == 0 and "VIC-20 started" in r.stdout + r.stderr,r.stdout)
        Check("-memory with nothing after it does no harm",Run("-memory").returncode == 0)
        open(os.path.join(home,"x.tap"),"wb").write(b"C64-TAPE-RAW" + bytes(200))
        r = Run("-load",os.path.join(home,"x.tap"))
        Check("-load of a tape says that it can't",  "can't be started" in r.stdout + r.stderr,r.stdout)
        r = Run("-tape","nothing.tap")
        Check("and -tape of one that isn't there","can't be used" in r.stdout + r.stderr,r.stdout)
    print("{0} wrong".format(len(failed)))
    return 1 if failed else 0

if __name__ == "__main__":
    sys.exit(Main())
