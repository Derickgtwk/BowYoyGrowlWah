# Technical notes

## How the original circuit works

* **Q1** is a gain stage (~25×) whose base receives feedback through **R3** from node **X**.
  Between Q1's collector and X sit the follower **Q2**, capacitor **C7 (4.7 nF)** and, from X to
  ground, inductor **L1 (1.7 H)**. C7 + L1 form a resonator (≈ 1.78 kHz) inside the feedback loop.
* **VR1** (100 k) sets *how much* signal returns through the loop (via C4/C5). Little feedback puts
  the peak near 1.78 kHz; a lot of feedback drags it down to ~380 Hz. That is the wah sweep.
* **Wow**: the switch is open (NC) and R9 (1 MΩ) keeps the L2–C8 branch practically out of the circuit.
* **Yoy**: the switch grounds R9 and **L2 (330 mH) + C8 (22 nF)** become a branch on X: a series
  resonance at ≈ 1.87 kHz (a *notch*, the phaser-like sound) and a parallel resonance with L1 at
  ≈ 753 Hz (the peak now sits between ~350 and ~700 Hz).

## How it is modelled

The whole schematic (every R, C and L) is solved as a linear small-signal network and integrated
with the trapezoidal rule (= bilinear transform) at the host sample rate. The three transistors are
linearised hybrid-π models at the schematic's real DC operating point, using a **BC549C** as the
reference part (β ≈ 520, VBE ≈ 0.65 V @ 2 mA): Ic1 = 0.29 mA, Ic2 = 0.35 mA, Ic3 = 0.77 mA, Vc1 ≈ 4.5 V.

Not modelled: transistor non-linearity, saturation, noise, supply sag, HF transistor capacitances,
C2 (supply decoupling) and R10 (Q2's collector is an AC ground).

Result (Rs = 10 kΩ, log-law pot):

| Pedal | Wow peak | Yoy peak | Yoy notch |
|------:|---------:|---------:|----------:|
|   0 % |   383 Hz |   347 Hz |   1679 Hz |
|  30 % |   521 Hz |   438 Hz |   1753 Hz |
|  50 % |   683 Hz |   518 Hz |   1796 Hz |
|  70 % |  1001 Hz |   615 Hz |   1841 Hz |
| 100 % |  1763 Hz |   700 Hz |   1864 Hz |

## Verification (`Reference/`)

* `dc_op.py` — solves the DC operating point of the three transistors.
* `circuit.py` — analog reference model (frequency response and poles).
* `verify.py` — compiles `test_core.cpp` (plain g++, no JUCE) and compares the C++ core with the
  analog model: max error **0.0013 dB** in both modes across the whole pot travel, plus a stress
  test (fast sweep + mode switching + noise, 44.1 / 48 / 96 kHz) with no NaN. It exits non-zero on failure.
* All circuit poles are in the left half-plane (stable) at the 10 pot positions tested (0.2 % – 99.9 %), in both modes.
* `demo_render.cpp` renders `demo_growl_wah.wav` (0–8 s Wow, 8–16 s Yoy).

Core CPU cost: ≈ 1.5 % of one core in steady state (stereo, 48 kHz), ≈ 2.5 % during a continuous sweep.

## Tweakable constants

| File | Constant | Purpose |
|------|----------|---------|
| `BowWowCircuit.h` | `kSourceR` (10 kΩ) | Guitar output impedance; changes the resonator's damping |
| `BowWowCircuit.h` | `kGm1..3`, `kBeta` | Reference transistor (if changed, re-run `Reference/dc_op.py`) |
| `PluginProcessor.cpp` | `kPotTaper` | `Log` (default) or `Linear` — the schematic notes mention both pot types |
| `PluginProcessor.cpp` | `kVolumeMinDb` / `kVolumeMaxDb` | Volume knob range (−60 … +12 dB) |
| `PluginProcessor.cpp` | `kOutputTrim` (−6 dB) | ≈ unity average gain (the real circuit averages ~+6 dB, +20…25 dB at the peak) |

## Building per platform

**Windows** (Visual Studio 2022, "Desktop development with C++"):
```
cmake -B build
cmake --build build --config Release
```
Output: `build\BowYoyGrowlWah_artefacts\Release\VST3\Bow-Yoy Growl-Wah.vst3`

**macOS**
```
cmake -B build -G Xcode
cmake --build build --config Release
```

**Linux** (Debian/Ubuntu)
```
sudo apt install build-essential cmake libasound2-dev libjack-jackd2-dev libfreetype-dev \
     libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
     libxrandr-dev libxrender-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
Output on macOS/Linux: `build/BowYoyGrowlWah_artefacts/Release/VST3/`.

## Continuous integration

`.github/workflows/build.yml` runs on every push / pull request:

1. **DSP test** — `Reference/verify.py` (fails above 0.01 dB error or on NaN);
2. **VST3 build** on Windows, macOS (universal arm64 + x86_64, ad-hoc signed) and Linux, producing
   `BowYoyGrowlWah-<OS>.zip` artifacts;
3. **Release** — pushing a tag such as `v1.0.0` publishes the three zips as a GitHub Release.

It can also be started manually from *Actions → Build VST3 → Run workflow*.
