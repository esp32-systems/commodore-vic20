#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the VIC-20 in control.py.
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

NAME = "the VIC-20"
GREETING = "VIC20CONTROL"
ROMS = "commodore-vic20"
HAS = "start try turbo sound profile regs load type joy mouse nmi screen"
FRAME_RATE = 1108405 / (312 * 71)   # 50.04 frames a second
REGISTERS = ["A","X","Y","S","P","PC"]
FLAGS = ("P","NV-BDIZC")
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":16 }
PLAYERS = {}
DRIVES = { "8":"8","9":"9","10":"A","11":"B" }
CART_WORD = "CARTRIDGE"
START_DIRECTORY = "/software/commodore-vic20"
TYPING = (5,0)

ALIASES.update({ "memory":"ram" }) # Old words for them

#
#       The text on the screen, from the picture's own registers.
#
def ScreenLines(link):
    def IO(a): return int(link.Command("IO","{0:X}".format(a)),16)
    width,height = IO(0x9002) & 0x7F,(IO(0x9003) >> 1) & 0x3F
    start = ((IO(0x9005) >> 4) << 10) + ((IO(0x9002) & 0x80) << 2)
    data = ReadMemory(link,(start & 0x1FFF) | (0 if start & 0x2000 else 0x8000),width * height)
    lines = []
    for y in range(height):
        row = [ c & 0x7F for c in data[y * width:(y + 1) * width] ]
        lines.append("".join(chr(c + 0x40) if c < 0x20 else chr(c) if c < 0x40 else chr(c) if 0x41 <= c < 0x5B or 0x61 <= c < 0x7B else "." for c in row).rstrip())
    return lines

def InDrive(link,drive,name = None):                                            # (A drive always has something : a directory, / for none.)
    if name is not None and TakenOut(name): name = "/"
    return Text(link.Command("DISK",drive,*([ Name(name) ] if name is not None else []),timeout = 60))

@Command("cart [name | -]","what cartridge is in, or change it, and restart","media",(0,1))
def Cart(link,storage,words,args):
    ShowIn("cartridge",Text(link.Command(CART_WORD,*[ Given(w) for w in words ],timeout = 60)).replace(",",", "))
    if words: link.Command("RESET")

@Command("hertz [50 | 60]","PAL or NTSC. It resets it",words = (0,1))
def HertzCommand(link,storage,words,args):
    command = "hertz"
    Need(words,0,1,command + " [n]")
    n = [ "{0:X}".format(int(w) if command == "hertz" else Number(w)) for w in words ]
    now = int(link.Command(command.upper(),*n),16)
    print("{0}Hz".format(now) if command == "hertz" else "{0:X}".format(now))
    if words: link.Command("RESET")

@Command("ram [blocks]","what is added : 1 3K, and 8K each : 2 at $2000, 4 $4000, 8 $6000, 10 $A000. It resets it",words = (0,1))
def RamCommand(link,storage,words,args):
    command = "memory"
    Need(words,0,1,command + " [n]")
    n = [ "{0:X}".format(int(w) if command == "hertz" else Number(w)) for w in words ]
    now = int(link.Command(command.upper(),*n),16)
    print("{0}Hz".format(now) if command == "hertz" else "{0:X}".format(now))
    if words: link.Command("RESET")

@Command("tape [file | -] [play | stop | rewind]","","media",words = (0,2))
def TapeCommand(link,storage,words,args):
    moves = { "stop":"0","play":"1","rewind":"2" }
    reply = link.Command("TAPE",*[ moves[w] if w in moves else Name(w) for w in words ],timeout = 60).split()
    state = int(reply[1],16)
    print("{0} : {1}%, {2}".format(bytes.fromhex(reply[2]).decode("utf-8") if len(reply) > 2 else "none",int(reply[0],16),"turning" if state & 2 else "play is down" if state else "stopped"))

@Command("paddles <x> <y> [buttons]","turn them (0 to 255, decimal) ; the buttons are 4 and 8","input",words = (2,3))
def PaddlesCommand(link,storage,words,args):
    link.Command("PADDLES",*[ "{0:X}".format(int(w)) for w in words ])

@Command("io <address> [value]","read a chip's register, or write it","memory",words = (1,2))
def IoCommand(link,storage,words,args):
    print(link.Command("IO",*[ "{0:X}".format(Number(w)) for w in words ]))
