# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      viccart.py
#       Purpose :   Make cartridges that change the VIC's registers at known cycles.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 viccart.py <test> <pal | ntsc> <output>
#
#       Each frame it finds the exact cycle, by reading the raster every 2 lines less a cycle until it
#       reads the line before. Then each line is code that takes exactly that long, and writes registers
#       at cycles that move along from line to line.
#
# *******************************************************************************************
# *******************************************************************************************

import sys

TESTS = {                                                                       # name : what line n writes : (register, value), ...
    "colour":   lambda n:[ (15,(n * 37 + 11) & 0xFF),(15,(n * 91 + 8) & 0xFF),(14,(n * 16) & 0xFF) ],
    "reverse":  lambda n:[ (15,0x1E),(15,0x16),(15,0x1E) ],
    "origin":   lambda n:[ (0,(4 + n % 40)),(0,12) ],
    "columns":  lambda n:[ (2,n % 34),(2,0x80 | (n % 24)) ],
    "memory":   lambda n:[ (5,0xF0 if n & 8 else 0xC0),(5,0xF2),(5,0xF0) ],
    "rows":     lambda n:[ (3,(23 << 1) | (n >> 3 & 1)),(3,46) ],
    "fetch":    lambda n:[ (0,n % 71),(2,150 + n % 7) ],
}

class Code:
    def __init__(self,origin): self.b,self.origin = bytearray(),origin
    def put(self,*b): self.b += bytes(b)
    def here(self): return self.origin + len(self.b)
    def wait(self,cycles):                                                      # Exactly, without changing a register
        assert cycles == 0 or cycles > 1,cycles
        if cycles & 1: self.put(0x24,0xFB);cycles -= 3                          # BIT zero page
        while cycles >= 20: self.put(0x20,self.rts & 255,self.rts >> 8);cycles -= 12
        while cycles: self.put(0xEA);cycles -= 2

def Make(test,length,lines,ntsc):
    c = Code(0xA000)
    c.put(9,0xA0,9,0xA0,0x41,0x30,0xC3,0xC2,0xCD)
    c.put(0x78,0xD8,0xA2,0xFF,0x9A)                                             # $A009 : SEI CLD LDX #$FF TXS
    skip = c.here() + 3
    c.put(0x4C,(skip + 1) & 255,(skip + 1) >> 8);c.rts = c.here();c.put(0x60)
    c.put(0xA2,0)                                                               # The registers, the screen and its colours
    for r,v in enumerate((5 if ntsc else 12,25 if ntsc else 38,150,46,0,0xF0,0,0,0,0,0,0,0,0,0x50,0x1B)): c.put(0xA9,v,0x8D,r,0x90)
    fill = c.here()
    c.put(0x8A);c.put(0x9D,0,0x1E,0x9D,0,0x1F,0x9D,0,0x94,0x9D,0,0x95,0x9D,0,0x96,0x9D,0,0x97,*(b for page in range(0x10,0x1E) for b in (0x9D,0,page)))
    c.put(0xE8,0xF0,3,0x4C,fill & 255,fill >> 8)
    frame = c.here()
    first = 20                                                                  # Of the raster's register : line 40
    for r,v in ((0,5 if ntsc else 12),(2,150),(3,46),(5,0xF0),(14,0x50),(15,0x1B)): c.put(0xA9,v,0x8D,r,0x90)
    page = (c.here() + 3 + 255) & 0xFF00;c.put(0x4C,page & 255,page >> 8)       # A branch to another page takes a cycle more.
    c.put(*[0xEA] * (page - c.here()))
    a = c.here();c.put(0xAD,4,0x90,0xC9,first - 2,0xD0,(a - c.here() - 7) & 255) # (The first time it can be part way through it.)
    c.put(0xA2,first - 2)
    loop = c.here()                                                             # INX CPX BEQ is 9
    c.wait(length * 2 - 1 - 9);c.put(0xE8,0xEC,4,0x90,0xF0);c.put((loop - c.here() - 1) & 255)
    # It read the line before, a cycle before the change. How often it went round isn't known, but X is : wait until a line that is.
    loop = c.here();c.wait(length * 2 - 7);c.put(0xE8,0xE0,first + 12,0xD0);c.put((loop - c.here() - 1) & 255)
    pending = length * 4 - 3
    n = 0
    while n < lines and len(c.b) < 0x1F80:
        writes = TESTS[test](n)
        begin = n * 5 % 23;position = 0
        gap = (length - 8) // len(writes)
        for i,(r,v) in enumerate(writes):                                       # Each is LDA # STA : 6
            start = (n + i * gap) % (length - 6 * len(writes)) if len(writes) == 1 else i * gap + (n % max(1,gap - 7))
            w = pending + start - position
            if w == 1: w = 2;start += 1
            c.wait(w);pending = 0;c.put(0xA9,v,0x8D,r,0x90);position = start + 6
        pending += length - position
        if pending == 1: pending = 1
        n += 1
    c.put(0x4C,frame & 255,frame >> 8)
    c.b += bytes(0x2000 - len(c.b))
    return bytes(c.b)

if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in TESTS: sys.exit("viccart.py <{0}> <pal | ntsc> <output>".format(" | ".join(TESTS)))
    ntsc = sys.argv[2] == "ntsc"
    open(sys.argv[3],"wb").write(Make(sys.argv[1],65 if ntsc else 71,190,ntsc))
