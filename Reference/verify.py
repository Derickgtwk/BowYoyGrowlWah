"""Verification of Source/BowWowCircuit.h  (plain g++ + numpy/scipy, no JUCE).
Exits non-zero if any check exceeds its limit.   Usage:  python3 verify.py

 1. frequency response vs the analog reference: 4 sources x 2 modes x 3 pedal positions, at 44.1 / 48 / 96 kHz
 2. single-channel shortcut (copyChannelState) is exact
 3. stress: everything moving at once, loud noise, several sample rates, no NaN
"""
import numpy as np, subprocess, tempfile, os, sys
import circuit as ck

here = os.path.dirname(os.path.abspath(__file__))
tmp  = tempfile.mkdtemp()
exe  = os.path.join(tmp, "test_core")
subprocess.run(["g++", "-O2", "-std=c++17", "-o", exe, os.path.join(here, "test_core.cpp")], check=True)
fails = []
def check(name, value, limit, unit="dB"):
    ok = value <= limit
    print(f"  [{'ok' if ok else 'FAIL'}] {name}: {value:.4f} {unit} (limit {limit} {unit})")
    if not ok: fails.append(name)
def run(*args):
    subprocess.run([exe, *map(str, args)], check=True)

print("1. frequency response vs analog reference (bilinear warping accounted for)")
PRESETS = {"Line / DI": (500.0, 1e-4), "Single-coil": (6000.0, 2.4), "Humbucker": (8000.0, 4.5), "Hot humbucker": (14000.0, 8.0)}
checkf = np.array([60, 100, 200, 300, 400, 600, 800, 1000, 1300, 1700, 1850, 2000, 3000, 5000, 8000])
Nn = 1 << 17
for fs in (44100.0, 48000.0, 96000.0):
    worst = 0.0
    for name, (Rs, Ls) in PRESETS.items():
        for yoy in (0, 1):
            for wiper in (0.001, 0.25, 0.999):
                out = os.path.join(tmp, "ir.bin")
                run("ir", fs, wiper, yoy, Nn, out, Rs, Ls)
                H = np.abs(np.fft.rfft(np.fromfile(out))); fd = np.fft.rfftfreq(Nn, 1/fs)
                Hd = np.interp(checkf, fd, H)
                fa = fs/np.pi*np.tan(np.pi*checkf/fs)
                Ha = np.abs(ck.freq_resp(fa, wiper, bool(yoy), Rs=Rs, Lsrc=Ls))
                worst = max(worst, float(np.abs(20*np.log10(Hd/Ha)).max()))
    check(f"worst |error| at {fs/1000:g} kHz", worst, 0.01)

print("2. single-channel shortcut"); run("copy", 48000)
print("3. stress (everything moving, loud noise)")
for rate in (44100, 48000, 96000): run("stress", rate)

print()
if fails:
    sys.exit("FAILED: " + "; ".join(fails))
print("ALL CHECKS PASSED")
