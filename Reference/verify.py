"""Compiles test_core.cpp (plain g++, no JUCE) and compares the C++ implementation
of Source/BowWowCircuit.h with the analog small-signal reference in circuit.py.
Usage:  python3 verify.py"""
import numpy as np, subprocess, tempfile, os, sys
from circuit import freq_resp

here = os.path.dirname(os.path.abspath(__file__))
tmp  = tempfile.mkdtemp()
exe  = os.path.join(tmp, "test_core")
subprocess.run(["g++", "-O2", "-std=c++17", "-o", exe, os.path.join(here, "test_core.cpp")], check=True)

fs = 48000.0; Nn = 1 << 17
def cpp_ir(wiper, yoy):
    out = os.path.join(tmp, "ir.bin")
    subprocess.run([exe, "ir", str(fs), str(wiper), str(yoy), str(Nn), out], check=True)
    return np.fromfile(out)

checkf = np.array([60,100,200,300,400,600,800,1000,1300,1700,1850,2000,3000,5000,8000])
TOL_DB = 0.01
worst = 0.0
print(f"fs={fs:.0f}  max |error| in dB vs analog reference (bilinear-warp corrected)")
for yoy in (0, 1):
    for wiper in (0.001, 0.05, 0.25, 0.6, 0.999):
        h  = cpp_ir(wiper, yoy)
        H  = np.fft.rfft(h); fd = np.fft.rfftfreq(len(h), 1/fs)
        Hd = np.interp(checkf, fd, np.abs(H))
        fa = fs/np.pi*np.tan(np.pi*checkf/fs)
        Ha = np.abs(freq_resp(fa, wiper, bool(yoy)))
        err = 20*np.log10(Hd/Ha)
        worst = max(worst, float(np.abs(err).max()))
        print(f"  yoy={yoy} wiper={wiper:5.3f}  max|err| = {np.abs(err).max():.4f} dB")
print("stress test:")
for rate in ("44100", "48000", "96000"):
    subprocess.run([exe, "stress", rate], check=True)      # exit code 1 on NaN/inf

if worst > TOL_DB:
    sys.exit(f"FAIL: worst error {worst:.4f} dB > {TOL_DB} dB")
print(f"OK (worst error {worst:.4f} dB <= {TOL_DB} dB)")
