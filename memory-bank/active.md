# HitHand Audio - Active Development
## Текущий стек (Спринт 1: Ядро + ASIO)

### Архитектура
- **Audio Engine**: miniaudio (WASAPI/ASIO fallback) + dr_wav/dr_mp3/dr_flac
- **ASIO Host**: Steinberg ASIO SDK v2.4 - прямой доступ к буферу
- **VST3 Loader**: Steinberg VST3 SDK + IPlugView для нативных окон
- **DSP**: 64-bit float тракт + TPDF dithering на выходе
- **UI**: Direct2D (вейвформ) + ImGui (контролы)

### Ключевые файлы
- `src/core/AudioDocument.cpp` - Piece Table + Undo/Redo стек
- `src/asio/AsioHost.cpp` - ASIO host с нативным устройством
- `src/vst3/Vst3PluginChain.cpp` - 3-slot VST3 master chain
- `src/dsp/Equalizer.cpp` - 3-band mastering EQ (40Hz, 2.5kHz, 14kHz)
- `src/dsp/TpdDither.cpp` - TPDF dithering для 16/24-bit экспорта

### Мастер-шина
- **EQ**: Low (40 Hz), Mid (2.5 kHz, Q=0.8), High (14 kHz) ±6 dB
- **KNOB**: MONO (-3dB), VST BYPASS (с PDC компенсацией), DIM (-15 dB)

### Сборка
CMakeLists.txt настроен на FetchContent для всех зависимостей