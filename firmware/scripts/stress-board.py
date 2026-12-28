#!/usr/bin/env python3
"""Builds heavy patterns on the connected board, plays each and prints the processor load.

They go to a project of their own (STRESS, from pattern B01 on), in the first empty slot, and stay there to be listened to.
The project that was open is opened again at the end; changes in it that were not saved are lost.
  stress-board.py            make the project and measure
  stress-board.py --slot 2   only measure the patterns of the STRESS project that is already in slot 2
  stress-board.py --slot 2 --build   make its patterns again first
"""
import argparse, glob, os, re, sys, termios, time

SOURCE, TRIGGER, FX, MASTER, STEP, NAME, MACHINE, PLAY, STOP = 2, 7, 12, 14, 16, 21, 9, 0, 1   # md::CommandKind
FILTER, RESONATOR, AMP, DRIVE, LFO1, LFO2, LEVEL = range(7)                                     # track pages
DEFAULTS = {FILTER: (0, 127, 0, 0, 0, 32, 64, 0), RESONATOR: (0, 48, 72, 64, 100, 0, 64, 64), DRIVE: (0, 0, 64, 0, 0, 64, 0, 0),
            LFO1: (80, 4, 64, 0, 0, 0, 0, 64), LFO2: (80, 4, 64, 0, 0, 0, 0, 64), LEVEL: (100,) + (0,) * 7}
# machine numbers of catalog.h
TRX = [3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 5, 9, 4]
R808 = [43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58]
PI = [22, 23, 24, 25, 26, 27, 28, 29, 30, 22, 23, 24, 27, 28, 29, 30]
MIX = [15, 4, 9, 10, 22, 23, 30, 29, 1, 16, 20, 21, 42, 37, 34, 58]
HITS = ["x...x...x...x...", "....x.......x...", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "x..x..x...x..x..", "....x..x....x...", "xxxxxxxxxxxxxxxx", "x.......x.......",
        "..x..x....x..x..", "x.....x...x.....", ".x.x.x.x.x.x.x.x", "x.......x...x...", "x..x....x..x....", "x.x...x.x.x...x.", "..xx..x...xx..x.", "....x...x.....x."]
FILTERED = {FILTER: {0: 30, 1: 70, 2: 60, 5: 60, 6: 90, 7: 40}}
DRIVEN = {DRIVE: {1: 50, 2: 74, 7: 20}}
SENDS = {DRIVE: {3: 25, 4: 30}}
LFOS = {LFO1: {0: 90, 3: 9, 7: 90}, LFO2: {0: 70, 3: 1, 7: 80}}     # to the filter's BASE and SOURCE A
STRING, MODAL = {RESONATOR: {0: 1, 3: 50}}, {RESONATOR: {0: 4, 3: 50}}


def both(*sets):
    out = {}
    for one in sets:
        for page, values in one.items():
            out.setdefault(page, {}).update(values)
    return out


ALL = both(FILTERED, DRIVEN, SENDS, LFOS, STRING)
CASES = [("16 TRX", TRX, {}, 0), ("16 808", R808, {}, 0), ("16 PI", PI, {}, 0), ("16 MIXED", MIX, {}, 0),
         ("MIX FILTER", MIX, FILTERED, 16), ("MIX DRIVE", MIX, DRIVEN, 16), ("MIX 2 LFO", MIX, both(LFOS, FILTERED), 16), ("MIX STRING 8", MIX, STRING, 8), ("MIX MODAL 8", MIX, MODAL, 8),
         ("ALL FX 4", MIX, ALL, 4), ("ALL FX 8", MIX, ALL, 8), ("ALL FX 12", MIX, ALL, 12), ("ALL FX 16", MIX, ALL, 16), ("PI ALL FX 16", PI, ALL, 16),
         ("TRX ALL FX 4", TRX, ALL, 4), ("TRX ALL FX 8", TRX, ALL, 8), ("TRX ALL FX 16", TRX, ALL, 16)]
FIRST = 16   # B01


class Board:
    def __init__(self):
        self.open()

    def open(self):
        ports = glob.glob("/dev/cu.usbmodem*")
        if not ports:
            sys.exit("No board on USB.")
        self.fd = os.open(ports[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        m = termios.tcgetattr(self.fd)
        m[0] = m[1] = m[3] = 0
        m[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        termios.tcsetattr(self.fd, termios.TCSANOW, m)
        self.rest = b""

    def ask(self, text, answer, wait=2.0):
        """Sends a line and returns the first answer that starts with `answer`."""
        os.write(self.fd, text.encode() + b"\n")
        end = time.monotonic() + wait
        while time.monotonic() < end:
            try:
                self.rest += os.read(self.fd, 4096)
            except BlockingIOError:
                time.sleep(.001)
            *lines, self.rest = self.rest.split(b"\n")
            for line in lines:
                line = line.decode(errors="replace").strip()
                if line.startswith(answer):
                    time.sleep(.003)     # the board takes the next line only when it is done with this one
                    return line[len(answer):].strip()
        if wait > 1:
            sys.exit(f"The board did not answer to: {text}")

    def set(self, kind, track=0, step=0, control=0, value=0, times=1):
        if self.ask(f"set {kind} {track} {step} {control} {value} {times}", "set|") != "1":
            sys.exit(f"Refused: set {kind} {track} {step} {control} {value}")

    def select(self, pattern):
        self.ask(f"store select {pattern}", "store|")

    def flash(self, what, slot, name=""):
        """An action that writes the flash. USB stands still meanwhile and can lose the answer, so look at what is open after it."""
        os.write(self.fd, f"store {what} {slot} {name}".strip().encode() + b"\n")
        time.sleep(3.5)
        for _ in range(8):
            os.close(self.fd)
            self.open()
            self.rest = b""
            state = self.ask("state", "project|", 1)
            if state:
                return state          # "2 STRESS (changed)  free sectors 720"
        sys.exit(f"The board did not come back after: store {what}")


def build(b, number, name, machines, pages, tracks):
    b.select(FIRST + number)
    for i, c in enumerate(name + "\0"):
        b.set(NAME, step=i, value=ord(c))
    for t, machine in enumerate(machines):
        b.set(MACHINE, t, value=machine)
        for step, c in enumerate(HITS[t]):
            if c == "x":
                b.set(STEP, t, step, 1, 100)
        wanted = both({LEVEL: {0: 70}}, pages if t < tracks else {})
        for page, values in wanted.items():
            for i, v in values.items():
                turn = v - DEFAULTS[page][i]
                if turn:
                    b.set(FX, t, 0, page * 8 + i, int(turn > 0), abs(turn))


def load(b):
    answer = b.ask("load", "load|", 1) or b.ask("load", "load|")      # a line gets lost now and then
    return tuple(map(int, re.match(r"avg (\d+)% peak (\d+)% left out (\d+)", answer).groups()))


def measure(b, number, name):
    b.set(STOP)
    b.select(FIRST + number)
    while load(b)[2]:                # what the last pattern made it leave out comes back first
        time.sleep(.2)
    time.sleep(.5)
    load(b)
    b.set(PLAY)
    parts = []
    for _ in range(3):
        time.sleep(2)
        parts.append(load(b))
    b.set(STOP)
    print(f"{chr(66 + number // 16)}{number % 16 + 1:02}  {name:14} average {max(x[0] for x in parts):3}%  peak {max(x[1] for x in parts):3}%  left out after 2, 4, 6 s: {parts[0][2]} {parts[1][2]} {parts[2][2]}", flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--slot", type=int, help="the slot (1..128) of a STRESS project made earlier")
    p.add_argument("--build", action="store_true", help="make the patterns of that project again")
    p.add_argument("--first", type=int, default=1, help="start at this one of the patterns")
    p.add_argument("--home", type=int, help="the slot to open at the end, if not the one that is open now")
    args = p.parse_args()
    slot, make = args.slot, args.build or not args.slot
    b = Board()
    home = int(re.match(r"(\d+)", b.ask("state", "project|")).group(1)) - 1
    b.set(STOP)
    if slot:
        if not b.flash("open", slot - 1).startswith(f"{slot} STRESS"):
            sys.exit("That is not a STRESS project.")
    else:
        for slot in range(1, 129):    # a slot in use stays as it is
            if b.flash("new", slot - 1, "STRESS").startswith(f"{slot} STRESS"):
                break
        else:
            sys.exit("No empty slot, or no room.")
    if make:
        for i, case in list(enumerate(CASES))[args.first - 1 if args.slot else 0:]:
            build(b, i, *case)
        print(f"Project STRESS in slot {slot}, save:", "FAILED" if "(changed)" in b.flash("save", 0) else "done", flush=True)
    try:
        for i, case in list(enumerate(CASES))[args.first - 1:]:
            measure(b, i, case[0])
    finally:
        b.set(STOP)
        print("Open now:", b.flash("open", args.home - 1 if args.home else home))


main()
