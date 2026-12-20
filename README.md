# HitHand Master

**Standalone native mastering workstation and waveform editor engineered with zero external dependencies.**

**Author:** Dwane Kimbrough (`dwfirst`) · **Platform:** Windows 10/11 (x64) · macOS Universal (Apple Silicon & Intel), macOS (Universal arm64 + x86_64) · **License:** MIT

[![Download Latest Release](https://img.shields.io/github/v/release/dwfirst/HitHand_master?style=for-the-badge&label=Download%20Latest&color=brightgreen)](https://github.com/dwfirst/HitHand_master/releases/latest)
[![Total Downloads](https://img.shields.io/github/downloads/dwfirst/HitHand_master/total?style=for-the-badge&color=blue)](https://github.com/dwfirst/HitHand_master/releases)
[![Donate](https://img.shields.io/badge/Support-Crypto-F7931A?style=for-the-badge&logo=bitcoin&logoColor=white)](#support-the-project)

![HitHand Master Studio Interface](assets/screenshot.png)

## Engineering Origin Story

This workstation began with a simple goal: open a WAV sample, boost its gain slightly, and save it without launching a heavy DAW. Through dozens of iterations, it evolved into a complete 64-bit mastering environment:

- **Compiler & SDK Battles:** Resolved strict MSVC C++17 rules, Windows SDK macro conflicts, and Direct2D/DirectWrite header collisions.
- **The VST3 Pivot:** Originally designed as an external VST3 plugin host with floating windows and folder scanners. Halfway through development, the entire VST3 layer was removed in favor of deterministic, custom 64-bit double-precision DSP written from scratch.
- **Click-Free DSP & Musical Ballistics:** Replaced crackling phase rotation with per-sample interpolated 2nd-order All-Pass filters, decoupled UI rendering via non-blocking `try_to_lock` and atomic `waveRevision` caching, removed sub-cut EQ bumps, and added unity-gain tube/iron saturation with a 140 ms auto-release True-Peak limiter.
- **Trackball-First Ergonomics:** Replaced cluttered routing indicators with a sequential Reason-style patchbay (cables auto-disconnect on bypass), added dedicated `S` (Solo) badges on every EQ band, and built cursor-anchored waveform zooming (`1.0x - 32.0x`).

## Software Features & Architecture

Built strictly in native C++17 against Windows `d2d1`, `dwrite`, `winmm`, `ole32`, and Windows Media Foundation, with a native Cocoa/CoreAudio/CoreGraphics/CoreText implementation on macOS (no Electron, Qt, or JUCE).

### 1. Waveform Editor & Acoustic Generators
- **Non-Destructive Zoom & Navigation:** Cursor-anchored mouse-wheel zoom (`1.0x - 32.0x`) with horizontal panning (`Shift + Wheel`).
- **Sample Editing Tools:** Region selection (`SEL`), zero-crossing cut & crossfade splice (`SPLIT` / `Delete`), `TRIM`, raised-cosine `FADE IN` / `FADE OUT`, and a 20-step `Ctrl+Z` undo stack.
- **Calibration Noise Generators:** Built-in Paul Kellet Pink Noise (`-3 dB/oct`) and inverse Fletcher-Munson Grey Noise.

### 2. 64-Bit 4-Module Mastering Rack & Routing
- **Module 1 — Phase & Elliptical M/S Matrix:** Stereo width (`-25%` to `+240%`), elliptical Side High-Pass (`15 - 310 Hz`), All-Pass phase rotation (`-180` to `+180` deg), and M/S balance (`+/- 6 dB`).
- **Module 2 — Passive-Tube EQ & Resonance Notches:** Proportional-Q and Butterworth shelves (`SUB 65 Hz`, `BODY 300 Hz`, `PRES 3.8 kHz`, `AIR 10.5 kHz`, `+/- 15 dB`), two surgical notches (`NOTCH LO` / `NOTCH HI`, `-12.5 dB`, `Q = 5.5`) with a live spectrum guide line, and per-band `S` (Solo).
- **Module 3 — 3-Band Opto Multicomp:** Phase-coherent Low/Mid/High crossover with optical envelopes, parallel `MIX`, and 6-LED Gain Reduction meters per band.
- **Module 4 — Iron-Tube Saturation & True-Peak Limiter:** Unity-gain asymmetric 12AU7 tube drive, nickel transformer rounding, Stereo/M-S switchable True-Peak limiter (`140 ms` auto-release), and Output Trim.
- **Dynamic Patchbay & Routing:** Sequential Reason-style patchbay with auto-disconnecting cables on bypass and signal-order toggles (`M/S` post-EQ, `SAT` pre-Comp, `M/S` Limiter Link).

### 3. Master Console, Metering & Multi-Format Export
- **Console Strip & Monitor Calibration:** 3-band Master EQ (`85 Hz / 2.2 kHz / 8.5 kHz` with Solo), `MONO`, `DIM`, monitor reference calibration (`MON REF`, automatically bypassed on render), and 4 non-volatile preset slots (`P1 - P4`) with a dedicated `SAVE` confirmation button.
- **Metering & ITU-R BS.1770 Telemetry:** 36-band logarithmic spectrum analyzer (`25 Hz - 19.5 kHz`) with 4-zone resonance readout, Mid/Side X-Y goniometer, phase correlation bar, and 4 telemetry screens (`True Peak / RMS`, `Energy %`, `Punch dB`, `LUFS`).
- **Multi-Format Export:** Native `File -> Save / Save As` export with progress bar supporting **WAV 16-bit / 44.1 kHz**, **WAV 24-bit / 48 kHz**, **WAV 32-bit Float / 96 kHz**, and **MP3 320 kbps**.

## Building from Source (Windows x64)

```powershell
git clone https://github.com/dwfirst/HitHand_master
cd HitHand_master
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The standalone executable (`~3 MB`) is generated at `build\Release\HitHand_Master.exe`.

## Building from Source (macOS Universal)

Build on macOS with Xcode Command Line Tools and CMake 3.20 or newer:

```sh
cmake -S . -B build-macos -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build-macos --config Release --parallel
```

The `HitHand_Master.app` bundle is generated in `build-macos`. The release workflow packages it as a Universal `.dmg` and `.pkg`. macOS audio devices are selected through the Audio Output menu; audio files can be opened by the File menu or by dragging them onto the app. Presets are stored under `~/Library/Application Support/HitHand Audio/HitHand Master/`.

## License & Author

Copyright (c) 2026 **Dwane Kimbrough** (`dwfirst`). Source code released under the **MIT License**.






## Support the Project

This software is free and open-source. To support ongoing development, you can send crypto donations via native networks:

- **BTC (Bitcoin Mainnet):** `bc1qqy8h89ptfxsvnaxtzgjlj0rhdq8x4rph20m9he`
- **ETH (Ethereum Mainnet):** `0x8cBbafc63B9462164229174467aC7735eA5FE870`


**Warning:** Send only on native BTC/ETH mainnets; BEP-20, TRC-20, or other chains will permanently lose funds.

