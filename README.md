# Bow-Yoy Growl-Wah

A VST3 emulation of the **Schaller Bow-Wow Yoy-Yoy** — the rare, West German, dual-inductor wah pedal from the late 1960s.

The original pairs a thick, wide-ranging wah (**bow-wow**) with a second mode (**yoy-yoy**) that adds another resonant circuit for a thin, vocal, phaser-like sound. It is associated with Dave Stewart (Egg, Hatfield and the North, National Health), Tony McPhee of The Groundhogs and Can's Michael Karoli, and is reportedly the wah heard on Manu Dibango's *Soul Makossa*.

This plugin models the original schematic component by component — wah and Yoy-Yoy only, with no saturation, noise or transistor behaviour.

**[Listen to the demo](docs/demo_growl_wah.wav)**

## Controls

| Control | Type | Function |
|---------|------|----------|
| **Pedal** | knob | Heel (~380 Hz peak) → toe (~1.75 kHz peak) |
| **Wow / Yoy** | button | Off = Wow (classic wah) · Lit = Yoy Yoy |
| **Volume** | knob | −∞ … +12 dB, 0 dB by default |

Mono or stereo. Like the original pedal, it is 100 % wet.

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

Independent project, not affiliated with or endorsed by Schaller. Product and artist names are used for identification only.

## License

Source code in `Source/` and `Reference/`: free to use. JUCE is licensed under AGPLv3 or a commercial license — respect the one you choose when distributing the compiled plugin.
