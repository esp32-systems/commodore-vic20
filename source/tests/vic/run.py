# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Run viccart.py's cartridges, and check each picture.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py                  Check them against expected.txt
#       python3 run.py --write          Make expected.txt
#       python3 run.py --vice <xvic> <data>   Compare every pixel with VICE's (needs Pillow, and a display)
#
#       It needs no ROMs : it makes a KERNAL that only starts the cartridge, and characters that are
#       numbers from a formula. So GitHub can run it.
#
# *******************************************************************************************
# *******************************************************************************************

import hashlib,os,subprocess,sys,tempfile
import viccart

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"../../../build/vic20")
EXPECTED = os.path.join(HERE,"expected.txt")
FRAMES = 60

def MakeROMs(directory):
    kernal = bytearray(0x2000)
    kernal[0x1D22:0x1D25] = [0x6C,0x00,0xA0]                                    # JMP ($A000)
    kernal[0x1FFA:0x2000] = [0x22,0xFD] * 3
    characters = bytes(((n * 73) ^ (n >> 3) ^ (n >> 7)) & 0xFF for n in range(0x1000))
    files = { "basic-901486-01.bin":bytes(0x2000),"kernal.901486-07.bin":kernal,"kernal.901486-06.bin":kernal,
              "chargen-901460-03.bin":characters,"dos1541-325302-01+901229-05.bin":bytes(0x4000) }
    os.makedirs(directory)
    for name,data in files.items(): open(os.path.join(directory,name),"wb").write(data)

def Picture(work,test,machine):
    name = os.path.join(work,test + "-" + machine)
    open(name + ".a0","wb").write(viccart.Make(test,65 if machine == "ntsc" else 71,190,machine == "ntsc"))
    subprocess.run([PROGRAM,"-storage",work,"-headless","-speed","0","-frames",str(FRAMES),"-" + machine,"-load",name + ".a0","-screenshot",name + ".ppm"],
                   check = True,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    return name

#
#       VICE's picture is 284 (or 260) of the VIC's pixels across, 2 of its own for each.
#
def Compare(name,machine,xvic,data):
    from PIL import Image
    roms = os.path.join(os.path.dirname(name),"systems","roms","commodore-vic20")
    cycles = (71 * 312 if machine == "pal" else 65 * 261) * FRAMES + 400
    subprocess.run([xvic,"-default","-directory",data,"+sound","-" + machine,"-kernal",os.path.join(roms,"kernal.901486-07.bin"),"-chargen",os.path.join(roms,"chargen-901460-03.bin"),
                    "-limitcycles",str(cycles),"-exitscreenshot",name + ".png","-cartA",name + ".a0"],stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    ours,theirs = Image.open(name + ".ppm").convert("RGB"),Image.open(name + ".png").convert("RGB")
    width,height,left,wide,high,first,up = (240,288,160,4,2.5,16,4) if machine == "pal" else (216,240,100,5,3,0,7)
    pairs = [ (ours.getpixel((left + x * wide + 1,int(y * high) + 1)),theirs.getpixel(((x + first) * 2,y - up))) for y in range(up,height) for x in range(width) ]
    seen = {}
    for a,b in pairs: seen.setdefault(a,{}).setdefault(b,0);seen[a][b] += 1
    return sum(sum(n.values()) - max(n.values()) for n in seen.values()),len(pairs)

def Main():
    results,wrong = [],0
    expected = dict(line.split() for line in open(EXPECTED)) if os.path.exists(EXPECTED) else {}
    with tempfile.TemporaryDirectory() as work:
        MakeROMs(os.path.join(work,"systems","roms","commodore-vic20"))
        for test in viccart.TESTS:
            for machine in ("pal","ntsc"):
                name = Picture(work,test,machine)
                title = os.path.basename(name)
                if "--vice" in sys.argv:
                    different,total = Compare(name,machine,*sys.argv[2:4])
                    print("{0:14} {1} of {2} pixels are different".format(title,different,total));wrong += different != 0
                    continue
                results.append((title,hashlib.sha256(open(name + ".ppm","rb").read()).hexdigest()[:16]))
                ok = "--write" in sys.argv or expected.get(title) == results[-1][1]
                print("{0:14} {1}".format(title,"ok" if ok else "WRONG"));wrong += not ok
    if "--write" in sys.argv: open(EXPECTED,"w").write("".join("{0} {1}\n".format(*r) for r in results))
    return wrong

if __name__ == "__main__":
    sys.exit(1 if Main() else 0)
