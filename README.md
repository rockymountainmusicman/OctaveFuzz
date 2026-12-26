# Octave Fuzz

A VST3 (and standalone) octave-up fuzz with three voices. Songbird models a classic four-transistor circuit: a high-gain front end, a phase splitter and a diode full-wave rectifier. Velvet and Hornet make the octave first and clip it afterwards, so it stays strong at any Drive.

## Build

Requires CMake 3.22+ and a C++17 compiler. JUCE 8 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The VST3 lands in `build/OctaveFuzz_artefacts/Release/VST3/`. The GitHub Actions workflow builds for Windows, macOS and Linux and uploads the plugin as an artifact.

## Layout

```
Source/dsp/OctaveCircuit.h   JUCE-free circuit model (filters, clippers, diode rectifier)
Source/PluginProcessor.*     parameters, presets, mono/stereo handling
Source/PluginEditor.*        the face, a 1930s loudspeaker over the rooftops
Source/PrintLook.h           the house look shared with the other 1930s and 40s faces
art/                         the panel picture (drawn by art/source/panel.py) and the fonts
tests/DspTest.cpp            standalone DSP tests
tests/FaceShot.cpp           draws the face to a PNG and checks saved sessions
docs/circuit-notes.md        schematic-to-DSP mapping and assumptions
```

## Parameters

On, Voice (Songbird, Velvet, Hornet), Drive, Octave (0 is plain fuzz), Octave On (for a footswitch or automation), Tone, Mid Scoop (12 dB at 1 kHz), Dry Blend, Volume, Input Trim (-12 to +24 dB, default +6) and Output Trim (-12 to +12 dB).

At their defaults the parameters added in 0.2.0 leave the 0.1.0 sound exactly as it was, so old sessions open unchanged. The one exception: Output Trim now covers the dry signal too, so an old session that uses both Dry Blend and Output Trim changes its balance.

Factory presets are in the menu at the top right of the window. They do not change the Input or Output Trim. All but Default are set to be about as loud as bypass, measured on Telecaster takes.

Supported layouts: mono in/mono out, stereo in/stereo out (each side processed independently with the same settings), and mono in/stereo out.

## Playing tips

The octave is clearest with one note at a time, at low to moderate drive, and played higher up the neck or on the neck pickup. On Songbird the octave fades at high drive, as on the original circuit; Velvet and Hornet keep it.

## Installer and window size

The GitHub Actions run also builds a Windows installer (`OctaveFuzz-Setup.exe`, in the `OctaveFuzz-installer` artifact). It installs the VST3 into `C:\Program Files\Common Files\VST3\Umberfield Audio` and can optionally add the standalone app. The installer is unsigned, so Windows SmartScreen may warn when you run it.

The plugin window is resizable (drag the bottom-right corner) and keeps its proportions.

## Status

The DSP and face tests pass. The sound has not been compared with the hardware. See `docs/circuit-notes.md`.

## Installing (Windows, Mac and Linux)

Every push builds all three on GitHub. Open the run under **Actions** and download from its artifacts:

- **OctaveFuzz-Windows** (from *Build*): run `OctaveFuzz-Setup.exe`. The VST3 goes to `C:\Program Files\Common Files\VST3\Umberfield Audio`, the app to
  `C:\Program Files\Umberfield Audio`, with a Desktop shortcut if you want one.
  A copy from before the Umberfield Audio folder is removed. The bare VST3 is in the download too.
- **OctaveFuzz-Mac** (from *Build Mac*): open `OctaveFuzz-Mac.pkg`, for Intel and Apple Silicon, macOS 11 or later. It installs the VST3, the Audio
  Unit (Logic, GarageBand), and the app in *Applications / Umberfield Audio* with a Desktop shortcut if you want one. It is not signed with an Apple developer account, so the first time macOS
  blocks it: open *System Settings > Privacy & Security* and click *Open Anyway*.
- **OctaveFuzz-Linux** (from *Build*): unpack `OctaveFuzz-Linux.tar.gz` and run `./install.sh`. The VST3 goes to `~/.vst3/Umberfield Audio`, the app to
  the applications menu, with a Desktop shortcut if you want one.
  `./install.sh --uninstall` removes it. Built on Ubuntu 24.04 (needs glibc 2.39 or later).

## Bookends

The strip along the bottom puts the two amplifiers of Umberto's hand-built pedal around the whole plugin: a MOSFET booster with a
fixed 5k resistor in front and a Fetzer Valve JFET stage behind, with a volume knob ahead of the JFET. It is off by default and then a plain wire, so songs
saved before it sound the same. **Volume** at 0 dB is as loud as without Bookends; higher is louder and warmer. Switched on, the
two stages add about one sample of delay (0.02 ms), which is not reported to the host. Factory presets leave the strip as it is.
