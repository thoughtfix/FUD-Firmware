#!/usr/bin/env python3
"""Follow a FUD device (StickS3 or Cardputer ADV) over USB. Protocol: docs/pc-link.md

    pip install pyserial
    python fudlink.py                     detections as they come
    python fudlink.py --raw               the readings behind them too
    python fudlink.py --json              one JSON object per line, for other programs
    python fudlink.py --waterfall 24      or 433, 915. Detection pauses meanwhile
    python fudlink.py --list              ports that could be a FUD
    python fudlink.py --find              asks each of them: which are FUD, and what each can do

With more than one Espressif board plugged in, choose with --port. Ctrl+C stops.

In your own program:

    from fudlink import FudLink
    with FudLink("/dev/ttyACM0") as fud:
        for msg in fud.messages():
            if msg["type"] == "detection" and msg["alarming"]:
                print(msg["label"], msg["key"], msg["dbm"])

    fud.info["abilities"] tells what the board can do, such as "nrf24" or "gps". See docs/pc-link.md.

GPL-3.0, like FUD.
"""
import argparse
import json
import os
import sys
import time

import serial
from serial.tools import list_ports

PROTOCOL = 1
KEEP_ALIVE_S = 3            # FUD lets go after 10 silent seconds
CATEGORIES = {"TRK": "tracker", "CAM": "camera", "DRN": "drone", "SUB": "sub-GHz", "HAK": "hacker device", "ATK": "attack"}
RADIOS = {"B": "Bluetooth", "W": "Wi-Fi", "R": "RF board"}
BANDS = ("24", "433", "915")


class LinkError(Exception):
    """Something to tell the user."""


def checksum(body):
    x = 0
    for c in body.encode("latin-1"):
        x ^= c
    return x


def text(hexed):
    """Names come from strangers: drop anything that could drive a terminal."""
    return "".join(c for c in bytes.fromhex(hexed).decode("utf-8", "replace") if c.isprintable())


def abilities(f):
    """What the board can do. FUD builds without the field are judged by their radios."""
    if len(f) > 6 and f[6]:
        return f[6].split("+")
    return ["wifi", "ble"] + (["cc1101", "433", "915"] if f[4] == "1" else []) + (["nrf24"] if f[5] == "1" else [])


def parse(line):
    """A message as a dict, or None for FUD's ordinary log, a damaged line or a kind this does not know."""
    start, star = line.rfind("$"), line.rfind("*")
    if start < 0 or star < start:
        return None
    body = line[start + 1:star]
    try:
        if int(line[star + 1:star + 3], 16) != checksum(body):
            return None
        kind, *f = body.split(",")
        if kind == "H":
            return {"type": "hello", "firmware": f[1], "protocol": int(f[2]), "board": f[3], "cc1101": f[4] == "1", "nrf24": f[5] == "1",
                    "abilities": abilities(f)}
        if kind == "S":
            return {"type": "status", "uptime": int(f[0]), "free": int(f[1]), "lowest_free": int(f[2]), "lost": int(f[3]),
                    "radios": f[4], "battery": int(f[5]), "waterfall": BANDS[int(f[6])] if int(f[6]) >= 0 else None}
        if kind == "D":
            return {"type": "detection", "key": f[0], "radio": RADIOS.get(f[1], f[1]), "category": CATEGORIES.get(f[2], f[2]),
                    "confidence": f[3], "dbm": int(f[4]), "alarming": f[5] == "1", "by_name": f[6] == "1", "label": text(f[7]), "name": text(f[8])}
        if kind == "F":
            return {"type": "wifi", "channel": int(f[0]), "deauths": int(f[1]), "disassocs": int(f[2]), "broadcast": f[3] == "1",
                    "reason": int(f[4]), "sender": f[5], "dbm": int(f[6])}
        if kind == "J":
            return {"type": "busy24", "busy": int(f[0]), "channels": int(f[1])}
        if kind == "G":
            return {"type": "sub433", "peak": int(f[0]), "floor": int(f[1]), "strong": int(f[2])}
        if kind == "W":
            return {"type": "waterfall", "band": f[0], "first_khz": int(f[1]), "last_khz": int(f[2]), "levels": [int(c) for c in f[3]]}
        if kind == "K":
            return {"type": "ok", "command": f[0], "why": f[1] if len(f) > 1 else ""}
        if kind == "E":
            return {"type": "refused", "command": text(f[0])}
    except (ValueError, IndexError):
        pass
    return None


def ports():
    """Every Espressif board with built-in USB looks alike until it is asked, so this only lists them."""
    return [p for p in list_ports.comports() if p.vid == 0x303A]


class FudLink:
    def __init__(self, port=None, wait=8):
        if not port:
            found = ports()
            if len(found) != 1:
                raise LinkError("no Espressif board found. Is it plugged in?" if not found else
                                "several boards found, choose one with --port:\n" + "\n".join(f"  {p.device}  {p.serial_number}" for p in found))
            port = found[0].device
        self.port, self.buf, self.beat, self.info, self.wait = port, b"", 0, None, wait
        s = self.ser = serial.Serial()
        s.port, s.baudrate, s.timeout, s.write_timeout = port, 115200, 0.1, 2
        if os.name == "posix":
            s.exclusive = True
        s.dtr, s.rts = True, False        # RTS on while DTR is off would restart the board

    def __enter__(self):
        try:
            self.ser.open()
            self.ser.dtr = False
        except (serial.SerialException, OSError) as e:
            raise LinkError(f"cannot open {self.port}: {e}") from e
        try:
            end, asked = time.monotonic() + self.wait, 0     # it may be starting up
            while time.monotonic() < end:
                # Asked every second until it answers: a board nobody read has its USB buffer full of log, and FUD
                # drops a line rather than wait for room, so the first answer can be lost.
                if time.monotonic() - asked >= 1:
                    asked = self.beat = time.monotonic()
                    self.send("on")
                msg = self.read()
                if msg and msg["type"] == "hello":
                    self.info = msg
                    if msg["protocol"] != PROTOCOL:
                        raise LinkError(f"this FUD speaks protocol {msg['protocol']}, this program {PROTOCOL}")
                    return self
            raise LinkError(f"nothing on {self.port} answered. Is it FUD with the PC link?")
        except BaseException:
            self.ser.close()
            raise

    def __exit__(self, *_):
        try:
            self.send("off")
            self.ser.flush()
        except LinkError:
            pass
        self.ser.close()

    def send(self, command):
        """on, off, wf 24|433|915|off, radios all|cycle"""
        try:
            self.ser.write(f"link {command}\n".encode())
        except (serial.SerialException, OSError) as e:
            raise LinkError(f"lost {self.port}: {e}") from e

    def read(self):
        """One message, or None if nothing came within a tenth of a second. Call it often: it also keeps the link up."""
        if time.monotonic() - self.beat > KEEP_ALIVE_S:
            self.beat = time.monotonic()
            self.send("on")
        try:
            self.buf += self.ser.readline()     # may end part way through a line
        except (serial.SerialException, OSError) as e:
            raise LinkError(f"lost {self.port}: {e}") from e
        if not self.buf.endswith(b"\n"):
            return None
        line, self.buf = self.buf.decode("latin-1").strip(), b""
        return parse(line)

    def messages(self):
        while True:
            msg = self.read()
            if msg:
                yield msg


def find(wait=3):
    """[(port, hello)] for every Espressif board that answers as FUD. Each is let go at once."""
    out = []
    for p in ports():
        try:
            with FudLink(p.device, wait=wait) as fud:
                out.append((p, fud.info))
        except LinkError:
            pass
    return out


# ---------------------------------------------------------------- the demo

HEAT = (17, 19, 27, 39, 46, 226, 214, 202, 196)      # quiet to loud, 256-color terminal


def show_row(msg, color):
    if color:
        print("".join(f"\x1b[48;5;{HEAT[v]}m " for v in msg["levels"]) + "\x1b[0m")
    else:
        print("".join(" .:-=+*#@"[v] for v in msg["levels"]))


def describe(msg):
    t = msg["type"]
    if t == "detection":
        return (f"{'!' if msg['alarming'] else ' '} {msg['category']:13} {msg['label']:12} {msg['dbm']:4} dBm  {msg['confidence']}  "
                f"{msg['radio']:9} {msg['key']}  {msg['name']}")
    if t == "wifi":
        return f"  Wi-Fi: {msg['deauths']} deauths, {msg['disassocs']} disassociations" + (f", last on channel {msg['channel']}" if msg["deauths"] else "")
    if t == "busy24":
        return f"  2.4 GHz: {msg['busy']} of {msg['channels']} channels busy"
    if t == "sub433":
        return f"  433 MHz: strongest {msg['peak']} dBm, quietest {msg['floor']} dBm"
    if t == "status":
        return f"  status: up {msg['uptime']} s, {msg['free'] // 1024} KB free, battery {msg['battery']}%, radios {msg['radios']}, {msg['lost']} lines lost"
    if t == "refused":
        return f"  FUD did not take: {msg['command']}"
    return None


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--port", help="such as /dev/ttyACM0, /dev/cu.usbmodem1101 or COM5")
    a.add_argument("--list", action="store_true", help="show ports that could be a FUD")
    a.add_argument("--find", action="store_true", help="ask each port: which are FUD, and what each can do")
    a.add_argument("--waterfall", choices=BANDS, help="stream this band")
    a.add_argument("--radios", choices=("all", "cycle"), help="both at once or one at a time, until this ends")
    a.add_argument("--raw", action="store_true", help="also show raw readings and status")
    a.add_argument("--json", action="store_true", help="every message as JSON")
    a.add_argument("--seconds", type=float, help="stop after this long")
    args = a.parse_args()
    if args.list:
        for p in ports():
            print(p.device, p.serial_number)
        return 0
    if args.find:
        found = find()
        for p, i in found:
            print(json.dumps({"port": p.device, "mac": p.serial_number, **i}) if args.json else
                  f"{p.device}  {p.serial_number}  FUD {i['firmware']} on {i['board']}: {', '.join(i['abilities'])}")
        if not found and not args.json:
            print("no FUD found")
        return 0
    with FudLink(args.port) as fud:
        i, end = fud.info, time.monotonic() + (args.seconds or float("inf"))
        if args.json:
            print(json.dumps(i), flush=True)
        else:
            print(f"FUD {i['firmware']} on {i['board']}: {', '.join(i['abilities'])}", flush=True)
        if args.waterfall and not (i["nrf24"] if args.waterfall == "24" else i["cc1101"]):
            raise LinkError("this FUD has no radio for that band")
        if args.radios:
            fud.send(f"radios {args.radios}")
        if args.waterfall:
            fud.send(f"wf {args.waterfall}")
        edges = None
        while time.monotonic() < end:
            msg = fud.read()
            if not msg:
                continue
            if args.json:
                print(json.dumps(msg), flush=True)
            elif msg["type"] == "waterfall":
                if not edges:
                    edges = f"{msg['first_khz'] / 1000:g} MHz", f"{msg['last_khz'] / 1000:g} MHz"
                    print(edges[0] + edges[1].rjust(len(msg["levels"]) - len(edges[0])))
                show_row(msg, sys.stdout.isatty())
            elif msg["type"] in ("detection", "refused") or args.raw:
                line = describe(msg)
                if line:
                    print(time.strftime("%H:%M:%S"), line, flush=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(0)
    except LinkError as e:
        print(e, file=sys.stderr)
        sys.exit(1)
