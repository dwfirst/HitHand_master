# HitHand Audio - Редактор и обработка аудио дорожки

## 🎵 Описание

Профессиональный редактор аудио дорожки с архитектурой, ориентированной на качество звука и минималистичный подход.

### Ключевые особенности

#### 1. **Audio Engine & I/O**
- ✅ **WASAPI Exclusive / ASIO** (Windows) - прямой доступ к буферу
- ✅ **CoreAudio** (macOS) через miniaudio
- ✅ **miniaudio** - single-header библиотека без зависимостей
- ✅ **dr_wav, dr_mp3, dr_flac** - декодинг/энкодинг без оверхеда

#### 2. **Non-Destructive Editing**
- ✅ **Piece Table** - хранение волны в виде списка сегментов
- ✅ **Undo/Redo Stack** - мгновенная отмена действий (Trim, Cut, Fade, Normalize)
- ✅ Поддержка операций: Trim, Cut, Fade In/Out, Normalize

#### 3. **3-Slot VST3 Master Chain**
- ✅ Загрузка `.vst3` бандлов (Common Files\VST3, /Library/Audio/Plug-Ins/VST3)
- ✅ Последовательный прогон через 3 инстанса
- ✅ Нативные окна плагинов (IPlugView)
- ✅ **Bake / Render Selection** - применить цепочку к выделенному куску

#### 4. **Lightweight UI & Waveform Renderer**
- ✅ **Direct2D** - аппаратно-ускоренная отрисовка вейвформы
- ✅ Кэширование пиков для плавного зума до уровня сэмпла
- ✅ ImGui для контролов

#### 5. **64-bit Float Processing**
- ✅ Внутренняя разрядность **double (IEEE 754)**
- ✅ 24-битный файл конвертируется в double на входе
- ✅ Весь тракт (огибающая, EQ, фейдер) в 64 битах
- ✅ Проверка поддержки `kSample64` у VST3 плагинов

#### 6. **Native ASIO Host**
- ✅ Официальный Steinberg ASIO SDK напрямую
- ✅ Никаких Windows Mixer (WASAPI Shared)
- ✅ Прямой доступ к буферу Audient iD4 (48000 Hz, 24-bit)

#### 7. **TPDF Dithering**
- ✅ Треугольный дизеринг на выходе
- ✅ Экспорт в 24-bit / 16-bit WAV с TPDF
- ✅ Исключение искажений квантования в тихих хвостах

#### 8. **Master Chain (справа)**
- ✅ **3-Band Mastering EQ**:
  - Low: 40 Hz ±6 dB
  - Mid: 2.5 kHz, Q=0.8 ±6 dB  
  - High: 14 kHz ±6 dB
- ✅ Кнопка **MONO** - суммирование L+R с компенсацией -3 dB
- ✅ Кнопка **VST BYPASS** - обход всех 3 слотов VST3 (с PDC компенсацией)
- ✅ Кнопка **DIM (-15 dB)** - приглушение громкости

---

## 📁 Структура проекта

```
HitHand_master/
├── CMakeLists.txt                    # CMake конфигурация
├── README.md                         # Документация
├── memory-bank/
│   └── active.md                     # Активная разработка
├── include/                          # Заголовочные файлы
│   ├── core/
│   │   ├── AudioDocument.h          # Piece Table + Undo Stack
│   │   └── BufferManager.h          # Управление буферами
│   ├── asio/
│   │   └── AsioHost.h               # ASIO host
│   ├── vst3/
│   │   └── Vst3PluginChain.h        # 3-slot VST3 chain
│   ├── dsp/
│   │   ├── Equalizer.h              # 3-band EQ + Mono
│   │   └── Dither.h                 # TPDF dithering
│   └── ui/
│       └── WaveformRenderer.h       # Direct2D рендер
├── src/
│   ├── core/
│   │   ├── AudioDocument.cpp        # Piece Table реализация
│   │   ├── BufferManager.cpp
│   │   ├── PieceTable.cpp           # Сегментированное хранение
│   │   └── UndoStack.cpp            # Undo/Redo стек
│   ├── asio/
│   │   └── AsioHost.cpp             # ASIO host реализация
│   ├── vst3/
│   │   └── Vst3PluginChain.cpp      # VST3 chain
│   ├── dsp/
│   │   ├── Equalizer.cpp            # 3-band EQ
│   │   └── Dither.cpp               # TPDF dithering
│   └── ui/
│       └── WaveformRenderer.cpp     # Direct2D рендер
└── main.cpp                          # Главный файл
```

---

## 🚀 Сборка и запуск

### Требования
- Windows 10/11 (ASIO) или macOS
- Visual Studio 2019+ / Clang 13+
- CMake 3.16+

### Сборка
```bash
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

### Запуск
```bash
build/Release/HitHand_Master.exe
```

---

## 📦 Зависимости (через FetchContent)

| Библиотека | Описание |
|-----------|---------|
| **miniaudio** | Audio I/O (WASAPI/CoreAudio) |
| **dr_wav** | WAV декодер/энкодер |
| **dr_mp3** | MP3 декодер |
| **dr_flac** | FLAC декодер |
| **lame** | MP3 энкодер (320 kbps) |
| **Steinberg ASIO SDK** | Прямой ASIO host |
| **Steinberg VST3 SDK** | VST3 загрузка |
| **ImGui** | UI контролы |

---

## 🎛️ Мастер-шина (Master Chain)

### 3-Band EQ
```
Low:    40 Hz, Q=1.5, ±6 dB
Mid:    2.5 kHz, Q=0.8, ±6 dB
High:   14 kHz, Q=1.2, ±6 dB
```

### Кнопки
- **MONO** - L+R суммирование с -3 dB компенсацией
- **VST BYPASS** - обход всех VST3 плагинов (PDC компенсация)
- **DIM (-15 dB)** - приглушение громкости

---

## 📝 Лицензия

MIT License
