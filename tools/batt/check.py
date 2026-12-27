#!/usr/bin/env python3
"""check — read the batt test rig and judge it, instead of squinting at the panel.

tools/batt/batt.ino prints one line per 200ms:

    pin  1650 mV   cell  3300 mV     0%

Watching that scroll tells you roughly what the pin sees. It does not tell
you how steady the reading is, and it cannot tell you the one thing the
bench test exists to find: whether a 220k/220k divider reads lower than a
10k/10k one, which is the ADC loading a source it cannot drive. That is a
difference of a few tens of millivolts between two runs, and the eye is
the wrong instrument for it.

    ./tools/batt/check.py                       # 100 samples, judged against 1650mV
    ./tools/batt/check.py --expect 1813         # the 8.2k rung of the ladder
    ./tools/batt/check.py --save 220k.json      # record a run
    ./tools/batt/check.py --compare 220k.json 10k.json

No pyserial: arduino-cli is already a dependency and its monitor writes to
stdout, so this reads that.
"""

import argparse
import json
import os
import signal
import re
import statistics
import subprocess
import sys
import time

LINE = re.compile(r"pin\s+(\d+)\s*mV\s+cell\s+(\d+)\s*mV\s+(\d+)%(.*)")

# Two equal legs off 3V3. Half of 3.30V, which the firmware doubles back
# to the bottom of the curve - so a correct rig reads 0%, not a fault.
DEFAULT_EXPECT = 1650


def find_port():
    out = subprocess.run(["arduino-cli", "board", "list"],
                         capture_output=True, text=True).stdout
    for line in out.splitlines():
        if "Serial Port (USB)" in line:
            return line.split()[0]
    return None


def collect(port, want, timeout):
    """Read `want` parsed samples from the monitor, or as many as arrive."""
    # start_new_session so the whole group can be killed: arduino-cli
    # monitor spawns a serial-monitor helper that keeps the port open
    # after the parent dies, and a held port fails the next upload with
    # "Resource busy" rather than anything that names the cause.
    proc = subprocess.Popen(
        ["arduino-cli", "monitor", "-p", port, "-c", "baudrate=115200", "--raw"],
        stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1,
        start_new_session=True)
    rows, deadline = [], time.time() + timeout
    try:
        for line in proc.stdout:
            m = LINE.search(line)
            if m:
                rows.append({
                    "pin": int(m.group(1)),
                    "cell": int(m.group(2)),
                    "pct": int(m.group(3)),
                    "flag": m.group(4).strip(),
                })
                print(f"\r  {len(rows)}/{want} samples", end="", file=sys.stderr)
            if len(rows) >= want or time.time() > deadline:
                break
    finally:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
            proc.wait(timeout=5)
        except (ProcessLookupError, PermissionError, subprocess.TimeoutExpired):
            proc.kill()
        print(file=sys.stderr)
    return rows


def summarise(rows):
    pin = [r["pin"] for r in rows]
    return {
        "n": len(rows),
        "mean": statistics.fmean(pin),
        "median": statistics.median(pin),
        "min": min(pin),
        "max": max(pin),
        "stdev": statistics.pstdev(pin) if len(pin) > 1 else 0.0,
        "cell_mean": statistics.fmean([r["cell"] for r in rows]),
        "pct_median": statistics.median([r["pct"] for r in rows]),
        "flags": sorted({r["flag"] for r in rows if r["flag"]}),
    }


def report(s, expect, tol):
    print()
    print(f"  samples      {s['n']}")
    print(f"  pin          {s['mean']:.1f} mV  (median {s['median']:.0f},"
          f" {s['min']}-{s['max']}, sd {s['stdev']:.1f})")
    print(f"  cell         {s['cell_mean']:.0f} mV")
    print(f"  percent      {s['pct_median']:.0f}%")
    if s["flags"]:
        print(f"  flags        {', '.join(s['flags'])}")
    print()

    bad = []
    off = s["mean"] - expect
    if abs(off) > tol:
        bad.append(f"pin is {off:+.0f} mV off the expected {expect} mV")
        # The asymmetry is the point: a divider that reads low is the
        # classic high-impedance-source symptom. Reading high is wiring.
        if off < 0:
            bad.append("reading LOW is what ADC loading looks like -"
                       " re-run with 10k legs and --compare the two")
        else:
            bad.append("reading HIGH usually means the lower leg is open"
                       " or not reaching ground")
    if s["stdev"] > 15:
        bad.append(f"noisy: sd {s['stdev']:.1f} mV - check C1 is actually across"
                   " the lower leg")
    if s["max"] - s["min"] > 120:
        bad.append(f"spread {s['max'] - s['min']} mV is too wide to trust")

    if bad:
        print("  FAIL")
        for b in bad:
            print(f"    - {b}")
        return 1
    print(f"  PASS  within {tol} mV of {expect} mV, steady to {s['stdev']:.1f} mV")
    return 0


def compare(a_path, b_path):
    a = json.load(open(a_path))
    b = json.load(open(b_path))
    da, db = a["mean"], b["mean"]
    print()
    print(f"  {a_path:<20} {da:8.1f} mV   (sd {a['stdev']:.1f})")
    print(f"  {b_path:<20} {db:8.1f} mV   (sd {b['stdev']:.1f})")
    print(f"  difference           {da - db:+8.1f} mV")
    print()
    # Both rigs divide by two, so both should land on the same voltage.
    # Any gap is the ADC pulling the stiffer source less than the softer.
    if abs(da - db) <= 10:
        print("  PASS  the two dividers agree; source impedance is not"
              " affecting the reading")
        return 0
    print("  FAIL  the dividers disagree. The softer one is being loaded by the"
          " ADC.")
    print("        Fix in battery.h: space out the 16 reads in"
          " batteryMilliVolts(),")
    print("        or drop to 100k/100k, which halves the source impedance for")
    print("        21uA instead of 9.5uA - still negligible against the cell.")
    return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="default: the first USB serial port")
    ap.add_argument("--samples", type=int, default=100)
    ap.add_argument("--expect", type=int, default=DEFAULT_EXPECT,
                    help=f"expected pin reading in mV (default {DEFAULT_EXPECT})")
    ap.add_argument("--tol", type=int, default=40, help="tolerance in mV")
    ap.add_argument("--timeout", type=float, default=60.0)
    ap.add_argument("--save", metavar="FILE")
    ap.add_argument("--compare", nargs=2, metavar=("A", "B"))
    args = ap.parse_args()

    if args.compare:
        return compare(*args.compare)

    port = args.port or find_port()
    if not port:
        print("no board found; pass --port /dev/cu.usbmodemXXXX", file=sys.stderr)
        return 2

    print(f"reading {port} at 115200", file=sys.stderr)
    rows = collect(port, args.samples, args.timeout)
    if not rows:
        print("\nno readings parsed. Is tools/batt/batt.ino the sketch on the\n"
              "board? The main firmware does not print this.", file=sys.stderr)
        return 2

    s = summarise(rows)
    rc = report(s, args.expect, args.tol)
    if args.save:
        json.dump(s, open(args.save, "w"), indent=2)
        print(f"  saved {args.save}")
    return rc


if __name__ == "__main__":
    sys.exit(main())
