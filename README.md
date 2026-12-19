# HitHand Master // 64-Bit Pure DSP Mastering Console

> **A zero-dependency, sub-3 MB native Windows 64-bit mastering workstation & waveform editor written in pure C++17, Direct2D, DirectWrite, ASIO, and Windows Media Foundation.**

`[Language: English | Русский ниже ↓]`

---

## 1. Origin Story: From a "Simple Volume Booster" to a 64-Bit Mastering Lab

This project did not start as a flagship mastering console. The original goal was brutally utilitarian: **open a WAV sample, turn the volume up slightly, and re-save it without launching a heavy DAW.**

What followed was a long, exhausting, and uncompromising engineering marathon:
* **The Compiler & SDK Battles**: Dozens of iterations fighting MSVC C++17 strictness, Windows SDK header collisions (`D2D1_POINT_F` vs `D2D_POINT_2F`, `<shellapi.h>`, `min/max` macro traps), and linker quirks.
* **The Great VST3 Pivot**: Initially built as a third-party VST3 plugin host with floating editor windows and folder scanners. Halfway through, it became obvious that fighting external plugin SDKs ruined the speed and stability of a monolithic tool. The entire VST3 layer was ripped out by the roots and replaced with **custom 64-bit double-precision DSP algorithms written from scratch**.
* **Chasing Zero-Click Audio & Musical Ballistics**:
  * Phase rotation crackled until rewritten as a per-sample interpolated 2nd-order All-Pass filter.
  * UI waveform redraws caused harsh audio dropouts until the real-time callback was decoupled via non-blocking `try_to_lock` and atomic `waveRevision` caching.
  * Early shelf EQs created a resonant bump when cutting sub-bass, and early saturation/limiting crushed transients—both were re-engineered for unity-gain harmonic warmth and a `140 ms` program-dependent auto-release True-Peak limiter.
* **UX Overhauls & Trackball Ergonomics**: LED routing buses turned into visual clutter and were replaced by a **Reason-style sequential patchbay** (no crossing cables; bypassed modules automatically unplug). Middle-click shortcuts were replaced with trackball-friendly **`S` (Solo)** badges and `Alt/Ctrl + Drag` frequency isolation.

---

## 2. Architecture & Under the Hood

HitHand Master runs on a **64-bit IEEE double-precision floating-point DSP pipeline** with zero external frameworks (no Electron, no Qt, no JUCE).

### Signal Flow & 4-Module Analog-Modeled Rack
1. **Master Input & Non-Destructive Waveform Editor**:
   * **Cursor-Anchored Zoom (`1.0x – 32.0x`)** via mouse wheel + `Shift + Wheel` horizontal panning.
   * **Destructive Sample Tools**: `SEL` (region selection), `SPLIT` (visual razor cut), `TRIM`, `FADE IN`, `FADE OUT`, and a **20-step `Ctrl+Z` Undo stack**.
   * **Reference Noise Generators**: Built-in Paul Kellet **Pink Noise (`-3 dB/oct`)** and inverse Fletcher-Munson **Grey Noise** for acoustic and tonal calibration.
2. **Module 1 — Phase & Elliptical M/S Matrix**:
   * Stereo width (`-25%` mono-fold to `+240%` hyper-wide), Elliptical Side High-Pass (`15 – 310 Hz`), Smooth All-Pass Phase Rotation (`-180° .. +180°`), and M/S Balance (`±6 dB`).
3. **Module 2 — Passive-Tube Mastering EQ + Surgical Resonance Notches**:
   * Proportional-Q & Butterworth shelf curves (`SUB 65 Hz` with boost-only `130 Hz` dip, `BODY 300 Hz`, `PRES 3.8 kHz`, `AIR 10.5 kHz`, `±15 dB` travel).
   * **2 Surgical Notch Filters (`NOTCH LO` 38–650 Hz, `NOTCH HI` 650 Hz–12 kHz, `-12.5 dB`, `Q = 5.5`)** with a **live glowing blue frequency guide line** on the spectrum analyzer while sweeping.
   * **Band Solo (`S` button or `Alt/Ctrl + Drag`)** on every EQ band.
4. **Module 3 — 3-Band Opto Multicomp**:
   * Phase-coherent crossover splitting Low, Mid, and High bands with optical attack/release envelopes, parallel `MIX`, and **6-LED Gain Reduction (`GR`) meters** beneath each band.
5. **Module 4 — Iron-Tube Saturation & True-Peak Limiter**:
   * Unity-gain matched asymmetric 12AU7 tube harmonics (`TUBE DRV`), nickel output transformer rounding (`IRON SAT`), Stereo/M-S switchable True-Peak brickwall limiter (`140 ms` auto-release), and Output Trim.
6. **Master Console Strip & Monitor Calibration**:
   * 3-Band Console EQ (`85 Hz / 2.2 kHz / 8.5 kHz`, `±15 dB` with `Solo`), `MONO`, `DIM`, **Nearfield Monitor Reference Calibration (`MON REF: FLAT`)** active *only* on physical monitor outputs (automatically bypassed during file export), and a dual-LED oval aluminum fader.
7. **Precision Metering & Telemetry Suite**:
   * **36-Band Logarithmic Goertzel/DFT Spectrum Analyzer (`25 Hz – 19.5 kHz`)** with `+3 dB/oct` pink tilt, `0.45 s` peak-hold contour ridge, and **4-Zone Resonance Peak Readout (`LOW / L-MID / MID / HIGH`)**.
   * **Mid/Side X-Y Goniometer** with digital clip highlighting, Phase Correlation bar, and square-pixel `CH L / CH R / MID / SIDE` meters.
   * **4 Dimmed LCD Telemetry Screens (`400 ms` ITU-R BS.1770 integration)**: `True Peak / RMS`, `Energy Density %`, `Punch / Crest Factor dB`, and `Integrated/Momentary LUFS` with streaming platform targets (`Club -8`, `Apple -11`, `Spotify/YT -14`, `Broadcast -16`).
8. **Native Multi-Format Export Engine**:
   * Direct `SAVE` and `SAVE AS` with live progress bar: **WAV 16-bit / 44.1 kHz**, **WAV 24-bit / 48 kHz**, **WAV 32-bit IEEE Float / 96 kHz**, and **MP3 320 kbps** (via native Windows Media Foundation).

---

## 3. Build & Installation (Windows 10 / 11 x64)

### Requirements
* Windows 10 or Windows 11 (x64)
* Visual Studio 2022 (Desktop development with C++) & CMake 3.20+
* No external third-party libraries required (links strictly against native Windows `d2d1`, `dwrite`, `winmm`, `mfplat`, `mfreadwrite`, `mfuuid`).

### Build from Source
```powershell
git clone https://github.com
cd HitHand_master
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
The compiled standalone executable (`~3 MB`) will be located at `build\Release\HitHand_Master.exe`.

---
---

## 🇷🇺 Честная история создания (как это было на самом деле)

Изначально задача была максимально приземлённой: **сделать крошечный редактор, чтобы открыть сэмпл, чуть поднять громкость и пересохранить WAV, не запуская тяжёлую DAW.**

Но в процессе живой работы над звуком проект прошёл через десятки итераций, переработок и настоящую проверку нервов:

1. **Борьба с C++17, MSVC и Windows SDK**:
   - Было всё: забытые заголовки (`<shellapi.h>`), несовпадение структур Direct2D (`D2D1_POINT_F` и `D2D_POINT_2F`), конфликты макросов `min/max`, ошибки линковки и ручная вычистка кода после неудачных патчей.
2. **Жёсткий разворот и отказ от VST3**:
   - Сначала консоль писалась как хост для сторонних VST3-плагинов с плавающими окнами и сканером папок. В середине пути стало понятно, что борьба с чужими SDK убивает скорость, стабильность и идею монолитного инструмента. Весь слой VST3 вырезали под корень и переписали **все 4 прибора на чистой 64-битной математике с нуля**.
3. **Поиск студийного звука и победа над щелчками**:
   - Когда при повороте ручки фазы (`PHASE ROT`) появился треск, переписали фильтр на всепропускающий All-Pass с посэмпловой интерполяцией.
   - Когда при перерисовке волны появились жёсткие щелчки звука, перевели аудиотракт на неблокирующий `try_to_lock` и кэширование по счётчику `waveRevision`.
   - Когда выяснилось, что обычный Low-Shelf при убавлении низа даёт резонансный горб на 130 Гц, а сатуратор с лимитером слишком агрессивно жмут транзиенты — пересчитали формулы фильтров, добавили автокомпенсацию громкости в ламповом/трансформаторном каскаде и программно-зависимый авто-релиз лимитера (`140 мс`).
4. **Переделка интерфейса под реальную работу и трекбол**:
   - Боковые светодиодные дорожки посылов превратились в «визуальный ад» и нагружали рендер — заменили их на **последовательную патч-панель в стиле Reason** (провода без пересечений, при отключении модуля кабель выдёргивается сам).
   - Под трекбол (без средней кнопки мыши) сделали отдельные кнопки **`S` (Solo)** на каждой полосе EQ, зум дорожки колесом прокрутки (`1.0x – 32.0x`) и живую синюю линию на спектре при поиске резонансов ручками `NOTCH LO / HI`.
   - В финале добавили 4 экрана телеметрии (`Loudness`, `Energy`, `Punch`, `LUFS BS.1770`), генераторы `PINK` и `GREY` шума, а также экспорт в **16/44.1**, **24/48**, **32-bit Float/96** и **MP3 320 kbps** с полосой прогресса — и всё это уместилось в автономный `.exe` размером **~3 МБ**.
