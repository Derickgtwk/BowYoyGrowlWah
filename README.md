# Bow-Yoy Growl-Wah

A VST3 emulation of the **Schaller Bow-Wow Yoy-Yoy** — the rare, West German, dual-inductor wah pedal from the late 1960s.

The original pairs a thick, wide-ranging wah (**bow-wow**) with a second mode (**yoy-yoy**) that adds another resonant circuit for a thin, vocal, phaser-like sound. It is associated with Dave Stewart (Egg, Hatfield and the North, National Health), Tony McPhee of The Groundhogs and Can's Michael Karoli, and is reportedly the wah heard on Manu Dibango's *Soul Makossa*.

The plugin models the original schematic component by component: every resistor, capacitor and inductor, the coil parasitics (copper resistance, inter-turn capacitance, core loss) and the three BC109 transistors at their real operating point. It is a **clean** model: the response of the circuit, with no distortion, and it is light on the CPU (about 2 % of a core in stereo).

**[Listen to the demo](docs/demo_growl_wah.wav)**

![Bow-Yoy Growl-Wah GUI](docs/gui.png)

## Controls

| Control | Type | Function |
|---------|------|----------|
| **Pedal** | treadle | Heel (~380 Hz peak) → toe (~1.75 kHz peak). Drag up = toe down, down = heel down; double-click = 50 % |
| **Wow / Yoy** | toggle switch | Lever towards the end of the pedal = bow-wow (classic wah) · towards the treadle = yoy-yoy |
| **Volume** | knob | −∞ … +12 dB, 0 dB by default |
| **Impedance** | stepped knob | What is plugged in: Line / DI, Single-coil, Humbucker, Hot humbucker. The pedal's input is only ~17 kΩ, so passive pickups lose treble, as with the real thing. Loudness is matched across steps |
| **Bypass** | stomp + lamp | Lamp lit = effect on. Crossfaded; it is also the host's native bypass |

The window is resizable (50–200 %); all artwork is drawn in code, so it stays sharp at any size.

Mono or stereo, no latency. Like the original pedal, it is 100 % wet.

The resonant peak rises 14–15 dB above the input level, so a hot signal played at the peak frequency can exceed 0 dBFS; use **Volume** to make room.

## Download

Get the Windows, macOS or Linux build from the [Releases](../../releases) page and copy the `.vst3` to:

| OS | Folder |
|----|--------|
| Windows | `C:\Program Files\Common Files\VST3\` |
| macOS | `~/Library/Audio/Plug-Ins/VST3/` |
| Linux | `~/.vst3/` |

On macOS the plugin is not notarized; if your DAW refuses it, run `xattr -dr com.apple.quarantine "Bow-Yoy Growl-Wah.vst3"`.

## Build

Requires CMake ≥ 3.22 and a C++17 compiler. [JUCE](https://juce.com) 8 is downloaded automatically.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

How the circuit is modelled, verification results, per-platform notes and CI details are in [docs/TECHNICAL.md](docs/TECHNICAL.md).

## Disclaimer

Independent project, not affiliated with or endorsed by Schaller. Product and artist names, including the Schaller name shown on the pedal artwork, are used for identification only and belong to their owners.

## License

Source code in `Source/` and `Reference/`: free to use. JUCE is licensed under AGPLv3 or a commercial license — respect the one you choose when distributing the compiled plugin. The logo font (Sacramento, by Astigmatic) is under the SIL Open Font License 1.1: see `Resources/fonts/LICENSE-Sacramento.txt`.
