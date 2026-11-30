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

## What is modelled (factory-new, nominal parts, fresh 9 V battery)

| Part | Model |
|------|-------|
| R, C | nominal values, no ageing |
| L1 1.7 H / L2 0.33 H | P18/11 pot core, 3H1 ferrite. Series copper resistance 220 Ω / 60 Ω, inter-turn capacitance 100 pF / 80 pF across the winding, core-loss resistance 100 kΩ / 68 kΩ in parallel with the inductance (Rp ∝ L at constant loss angle, clamped to the 68–100 kΩ range) |
| Q1–Q3 | BC109B, hFE 320, small-signal model at the real DC operating point: Ic = 0.284 / 0.348 / 0.689 mA, Vc1 = 4.60 V, Vc3 = 4.30 V, Ve2 = 3.49 V (`Reference/dc_op.py`) |
| Guitar | open-circuit voltage behind a series R and the pickup inductance (see *Impedance*) |

It is **linear**: no clipping, no ferrite saturation. Not modelled either: Early effect, transistor junction capacitances, noise,
supply sag, temperature, ageing. That the original coils are P18/11 in 3H1 is a premise I could not confirm; it only sets the coil parasitics.

*Why there is no saturation:* a full non-linear version (Ebers-Moll transistors plus an algebraic ferrite law, 2× oversampled) was built and
measured before this one. In this circuit node X is pinned to Q1's base, which swings only ~0.2 V, so the coils stay at about 1 % of their saturation
current at most (P18/11-3H1, AL 3.4 µH: knee at 6.8 mA for L1, 15.5 mA for L2, even with 1.6 V at the input). Only the transistors would ever distort,
and that version cost ~15 % of a core. Keep a git tag on it if you want it back.

## How it is solved

Nodal analysis with the trapezoidal rule (bilinear transform) at the host sample rate and a **pre-inverted matrix** (`inv_`) that is re-inverted
only when a control moves. 21 nodes, no oversampling, no latency. With the controls parked a sample costs one 21×21 matrix–vector product.

The mono-on-stereo shortcut runs the circuit once when L and R are identical (`copyChannelState` hands channel 0's state to channel 1 the moment they differ).

## Response

Small-signal peaks (Line/DI, log-law pot):

| Pedal | Wow peak | Yoy peak | Yoy notch |
|------:|---------:|---------:|----------:|
|   0 % |   384 Hz |   349 Hz |   1615 Hz |
|  20 % |   472 Hz |   406 Hz |   1671 Hz |
|  50 % |   692 Hz |   523 Hz |   1753 Hz |
|  80 % |  1263 Hz |   660 Hz |   1827 Hz |
| 100 % |  1753 Hz |   702 Hz |   1852 Hz |

After the level trim the resonant peak is 13.9 dB (Line/DI) to 15.5 dB (Hot humbucker) above the input level, at the worst point of the sweep.

### Impedance

The pedal's input impedance is only **~17 kΩ** (R2 ∥ R1 + the base network). With a purely resistive source the control would only change
the volume, so the guitar is modelled as a voltage behind a series resistance **and the pickup inductance**, which is what loads against that input:

| Step | R | L | Typical source |
|------|--:|--:|----------------|
| Line / DI | 0.5 kΩ | ~0 | buffered / DI: nothing is loaded |
| Single-coil | 6 kΩ | 2.4 H | Strat-type |
| Humbucker | 8 kΩ | 4.5 H | PAF-type |
| Hot humbucker | 14 kΩ | 8 H | high output |

From Line/DI to Hot humbucker the treble (3 kHz relative to 500 Hz, Wow at 50 %) drops from −15.0 to −26.8 dB, and the toe peak falls from +20 to +7 dB.
Each step carries an output trim (−7.05 / −4.22 / −2.74 / −0.07 dB) that equalises the pink-noise-weighted average gain over the whole sweep, so the
selector changes tone, not loudness.

## Verification (`Reference/verify.py`, run by CI, about 10 s)

| Check | Result | Limit |
|-------|-------:|------:|
| Frequency response vs analog reference (4 sources × 2 modes × 3 pedal positions) at 44.1 kHz | 0.0004 dB | 0.01 dB |
| …at 48 kHz | 0.0007 dB | 0.01 dB |
| …at 96 kHz | 0.0071 dB | 0.01 dB |
| Single-channel shortcut vs two-channel run | bit-exact | exact |
| Stress: all controls moving, loud noise, 44.1 / 48 / 96 kHz | no NaN | none |

The analog reference (`Reference/circuit.py`) solves the same netlist in the frequency domain, with the bilinear warping of the host rate accounted for.
All poles are in the left half-plane at the pot positions tested, in both modes and for all four sources.
Supporting files: `dc_op.py` (operating point), `test_core.cpp` (harness; also `bench`), `demo_render.cpp` (renders the demo WAV).

## CPU

One core of my sandbox, `-O3`, stereo (L ≠ R), 48 kHz: **~1.8 %**. Mono-on-stereo tracks cost half.

## Tweakable constants

| File | Constant | Purpose |
|------|----------|---------|
| `BowWowCircuit.h` | `kDcr1/2`, `kCp1/2`, `kRp1/2` | Coil parasitics |
| `BowWowCircuit.h` | `kBetaF`, `kGm` | Transistor and operating point (re-run `Reference/dc_op.py` if you change them) |
| `PluginProcessor.cpp` | `kPotTaper` | `Log` (default) or `Linear`; the schematic notes mention both pot types |
| `PluginProcessor.cpp` | `kSources` | Pickup presets and their level trims |
| `PluginProcessor.cpp` | `kVolumeMinDb` / `kVolumeMaxDb` | Volume knob range (−60 … +12 dB) |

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

## Continuous integration and releases

`.github/workflows/build.yml` runs on every push / pull request:

1. **DSP test**: `Reference/verify.py` (fails if any check above exceeds its limit);
2. **VST3 build** on Windows, macOS (universal arm64 + x86_64, ad-hoc signed) and Linux, producing
   `BowYoyGrowlWah-<OS>.zip` artifacts.

The third job attaches those zips to a GitHub Release. It runs in two situations:

* **Pushing a tag that starts with `v`** (e.g. `v1.0.0`). Creating a release in the GitHub UI with a
  new tag does this. The binaries appear on the release page about 5 minutes later, once the build finishes.
* **Manual run with a tag**: *Actions → Build VST3 → Run workflow*, type the tag in the `tag` field.
  The release is created if it does not exist; if it does, the zips are simply attached to it.

Manual runs build the branch you select (normally `main`), not the commit the tag points to.
