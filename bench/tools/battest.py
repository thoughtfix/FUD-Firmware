# Battery test report from /fud/battest.csv (Settings > Bat Test on a board with an SD slot).
# usage: battest.py battest.csv                 the file copied off the card
#        battest.py --port PORT [--lines N]     pull it over USB with sdtail (default 3000 lines)
#
# For each run (one boot) and each stretch on battery: runtime, battery % and mV at the start and
# end, the average drain, and how the stretch ended (still running, back on USB, or the last row
# before the battery died). Then the drain split by what was on: screen, wardrive, GPS fix, Grove
# 5V, mode. The StickS3 reports no current, so drain is in %/h and mV/h; mV/h is the steadier one
# in the middle of the curve, % is the PMIC's estimate. Python 3; pyserial only for --port.
import csv, io, sys, time
from collections import defaultdict

def pull(port, lines):
    import serial
    s = serial.Serial(port, 115200, timeout=0.3)
    time.sleep(0.5); s.reset_input_buffer()
    s.write(f"sdtail /fud/battest.csv {lines}\n".encode())
    buf, end, quiet = b"", time.time() + 60, None
    while time.time() < end:   # printed by the scan task after its next BLE phase (up to ~10 s)
        d = s.read(65536); buf += d
        if b"/fud/battest.csv, " in buf or b"cannot open" in buf:
            if d: quiet = time.time()
            elif quiet and time.time() - quiet > 2: break
    return [ln[2:] for ln in buf.decode("utf-8", "replace").splitlines() if ln.startswith("  ")]

def load(lines):
    hdr = "time,run,elapsed_s,usb,vbus_mv,pct,mv,screen,mode,radio,wardrive,gps_fix,sats,ext5v,heap_kb,dets"
    keys = hdr.split(",")
    rows = []
    for ln in lines:
        p = ln.strip().split(",")
        if len(p) != len(keys) or p[0] == "time": continue   # header, or a partial first line from sdtail
        r = dict(zip(keys, p))
        try:
            for k in ("run", "elapsed_s", "usb", "vbus_mv", "pct", "mv", "screen", "wardrive", "gps_fix", "sats", "ext5v", "heap_kb", "dets"):
                r[k] = int(r[k])
        except ValueError:
            continue
        rows.append(r)
    return rows

def hm(s): return f"{s // 3600}h {s % 3600 // 60:02d}m"

def stretches(rows):
    """Split each run into stretches on battery (consecutive usb=0 rows)."""
    out, cur, last_run = [], [], None
    for r in rows:
        if r["run"] != last_run and cur: out.append((cur, "next boot")); cur = []
        last_run = r["run"]
        if r["usb"]:
            if cur: out.append((cur + [r], "back on USB")); cur = []
        else:
            cur.append(r)
    if cur: out.append((cur, "end of file"))
    return out

def report(rows):
    if not rows: print("no battery test rows"); return
    runs = sorted({r["run"] for r in rows})
    print(f"{len(rows)} rows, runs {', '.join(map(str, runs))}")
    by_state = defaultdict(lambda: [0.0, 0.0, 0.0])   # state -> [seconds, mV drop, % drop]
    for st, how in stretches(rows):
        bat = [r for r in st if not r["usb"]]
        if len(bat) < 2: continue
        a, z = bat[0], bat[-1]
        secs = z["elapsed_s"] - a["elapsed_s"]
        if how == "end of file": how = "last row (battery died, or still running)"
        elif how == "next boot": how = "next boot started (battery died or reset)"
        print(f"\nrun {a['run']}: {hm(secs)} on battery, {a['pct']}% -> {z['pct']}%, {a['mv']} -> {z['mv']} mV, ended: {how}")
        if secs >= 600:
            h = secs / 3600
            dp, dv = a["pct"] - z["pct"], a["mv"] - z["mv"]
            print(f"  average {dp / h:.1f} %/h, {dv / h:.0f} mV/h", end="")
            if dp > 0 and z["pct"] > 0: print(f"; at that rate empty in another {hm(int(z['pct'] / (dp / h) * 3600))}", end="")
            print()
        for p, q in zip(bat, bat[1:]):
            dt = q["elapsed_s"] - p["elapsed_s"]
            if dt <= 0 or dt > 600: continue
            for k in (f"screen={'on' if p['screen'] else 'off'}", f"wardrive={'on' if p['wardrive'] else 'off'}",
                      f"gps_fix={'yes' if p['gps_fix'] else 'no'}", f"ext5v={'on' if p['ext5v'] else 'off'}", f"mode={p['mode']}"):
                b = by_state[k]; b[0] += dt; b[1] += p["mv"] - q["mv"]; b[2] += p["pct"] - q["pct"]
    if by_state:
        print("\ndrain by state (all runs, rough: each minute is credited to the state at its start)")
        print(f"  {'state':<18}{'time':>9}{'mV/h':>8}{'%/h':>7}")
        for k in sorted(by_state):
            s, dv, dp = by_state[k]
            if s < 300: continue
            print(f"  {k:<18}{hm(int(s)):>9}{dv / (s / 3600):>8.0f}{dp / (s / 3600):>7.1f}")

if __name__ == "__main__":
    a = sys.argv[1:]
    if not a: print(open(__file__).read().split("\nimport")[0]); sys.exit(1)
    if a[0] == "--port":
        n = int(a[a.index("--lines") + 1]) if "--lines" in a else 3000
        lines = pull(a[1], n)
    else:
        lines = open(a[0], encoding="utf-8", errors="replace").read().splitlines()
    report(load(lines))
