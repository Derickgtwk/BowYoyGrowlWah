# Bow-Yoy Growl-Wah

A VST3 / CLAP emulation of the **Schaller Bow-Wow Yoy-Yoy** — the rare, West German, dual-inductor wah pedal from the late 1960s.

The original pairs a thick, wide-ranging wah (**bow-wow**) with a second mode (**yoy-yoy**) that adds another resonant circuit for a thin, vocal, phaser-like sound. It is associated with Dave Stewart (Egg, Hatfield and the North, National Health), Tony McPhee of The Groundhogs and Can's Michael Karoli, and is reportedly the wah heard on Manu Dibango's *Soul Makossa*.

The plugin models the original schematic component by component: every resistor, capacitor and inductor, the coil parasitics (copper resistance, inter-turn capacitance, core loss) and the three BC109 transistors at their real operating point. It is a **clean** model: the response of the circuit, with no distortion, and it is light on the CPU (about 2 % of a core in stereo).

**[Listen to the demo](docs/demo_growl_wah.wav)**

![Bow-Yoy Growl-Wah GUI](docs/gui.png)

## Controls

| Control | Type | Function |
|---------|------|----------|
| **Pedal** | treadle | Heel (~380 Hz peak) → toe (~1.75 kHz peak). Drag the treadle up = toe down, down = heel down; hold **Shift** for fine moves; mouse wheel works; double-click = 50 %. The HEEL–TOE slider on the base plate sets it directly |
| **Wow / Yoy** | toggle switch | Lever up = yoy-yoy, down = bow-wow (classic wah). Clicking anywhere on the pedal's head, or on the BOW-WOW / YOY-YOY readout on the base plate, also flips it |
| **Volume** | knob | −∞ … +12 dB, 0 dB by default |
| **Impedance** | stepped knob | What is plugged in: Line / DI, Single-coil, Humbucker, Hot humbucker. The pedal's input is only ~17 kΩ, so passive pickups lose treble, as with the real thing. Loudness is matched across steps |
| **Bypass** | stomp + lamp | Lamp lit = effect on; the label reads BYPASSED in red when off. Crossfaded; it is also the host's native bypass |

The window is resizable (50–200 %); all artwork is drawn in code, so it stays sharp at any size. The static artwork is cached, so automating the pedal only redraws the treadle.

Mono or stereo, no latency. Like the original pedal, it is 100 % wet.

The resonant peak rises 14–15 dB above the input level, so a hot signal played at the peak frequency can exceed 0 dBFS; use **Volume** to make room.

## Download

Get the Windows, macOS or Linux zip from the [Releases](../../releases) page. Each zip has both formats: copy the `.vst3` and/or the `.clap` (CLAP hosts: Bitwig, REAPER, FL Studio, Studio One...) to:

| OS | VST3 | CLAP |
|----|------|------|
| Windows | `C:\Program Files\Common Files\VST3\` | `C:\Program Files\Common Files\CLAP\` |
| macOS | `~/Library/Audio/Plug-Ins/VST3/` | `~/Library/Audio/Plug-Ins/CLAP/` |
| Linux | `~/.vst3/` | `~/.clap/` |

On macOS the plugin is not notarized; if your DAW refuses it, run `xattr -dr com.apple.quarantine "Bow-Yoy Growl-Wah.vst3" "Bow-Yoy Growl-Wah.clap"`.

## Build

Requires CMake ≥ 3.22 and a C++17 compiler. [JUCE](https://juce.com) 8 and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (for the CLAP build) are downloaded automatically.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

How the circuit is modelled, verification results, per-platform notes and CI details are in [docs/TECHNICAL.md](docs/TECHNICAL.md).

## Disclaimer

Independent project, not affiliated with or endorsed by Schaller. Product and artist names are used for identification only and belong to their owners. The pedal artwork carries the developer's name, not the Schaller logo.

## License

Source code in `Source/` and `Reference/`: free to use. JUCE is licensed under AGPLv3 or a commercial license — respect the one you choose when distributing the compiled plugin. The logo font (Sacramento, by Astigmatic) is under the SIL Open Font License 1.1: see `Resources/fonts/LICENSE-Sacramento.txt`.
