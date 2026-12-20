#include <functional>
#include <vector>
#pragma once
#include "../ASIO/ASIOHost.h"
#include "../Core/BufferManager.h"
#include "MasterBus.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace HitHand { namespace Master {

class AudioEngine {
public:
    static constexpr size_t kScopeSize = 1024;

    AudioEngine() = default;
    ~AudioEngine();

    bool init(uint32_t sampleRate = 48000, uint32_t bufferFrames = 512);
    void shutdown();

    void play();
    void pause();
    void stop();
    void togglePlay();
    bool isPlaying() const { return playing.load(std::memory_order_acquire); }

    bool loadFile(const std::string& path);
    bool saveMasterFile(const std::string& path);
    bool saveMasterFormatted(const std::string& path, int formatPreset, std::function<void(float)> onProgress = nullptr);
    float getExportProgress() const { return exportProgress.load(std::memory_order_acquire); }
    bool savePresetSlot(int slot); // -1 = autosave state, 0..3 = P1..P4
    bool loadPresetSlot(int slot);
    int getActivePresetSlot() const { return activePresetSlot.load(std::memory_order_acquire); } // 0=16/44.1, 1=24/48, 2=32f/96, 3=MP3 320k
    std::string getLoadedFilePath() const { return loadedFilePath; }
    void loadTestSignal();
    void setNoiseMode(int mode) { noiseMode.store(mode, std::memory_order_release); } // 0=Off, 1=Pink, 2=Grey
    int getNoiseMode() const { return noiseMode.load(std::memory_order_acquire); }

    size_t getPlayhead() const { return playhead.load(std::memory_order_acquire); }
    void setPlayhead(size_t frame);
    void setSelection(size_t startFrame, size_t endFrame);
    size_t getSelStart() const { return selStart.load(std::memory_order_acquire); }
    size_t getSelEnd() const { return selEnd.load(std::memory_order_acquire); }
    size_t getSplitFrame() const { return splitFrame.load(std::memory_order_acquire); }
    uint32_t getWaveRevision() const { return waveRevision.load(std::memory_order_acquire); }
    void trimToSelection();
    void splitAtPlayhead();
    void cutSelection();
    void applyFadeIn();
    void applyFadeOut();
    void undoEdit();
    size_t getTotalFrames() const;
    uint32_t getSampleRate() const { return sampleRate.load(std::memory_order_acquire); }
    std::string getLoadedFileName() const { return loadedFileName; }
    std::string getDeviceName() const { return audioOut.getDeviceName(); }
    int getActiveDriverIndex() const { return audioOut.getActiveDriverIndex(); }
    bool selectAudioDriver(int driverIndex, void* hostHwnd = nullptr);
    void setHostWindow(void* hwndPtr) { hostWindow = hwndPtr; }
    void openAsioControlPanel() { audioOut.openControlPanel(); }

    void copyWaveformPeaks(std::vector<float>& outMin, std::vector<float>& outMax, size_t numBins, double viewStart = 0.0, double viewEnd = 1.0) const;
    void copyScopeData(std::array<float, kScopeSize>& outScope) const;

    MasterBus& getMasterBus() { return masterBus; }
    const MasterBus& getMasterBus() const { return masterBus; }

private:
    struct EditSnapshot {
        Core::AudioBuffer buffer;
        size_t playhead = 0;
        size_t selectionStart = 0;
        size_t selectionEnd = 0;
        size_t splitFrame = 0;
    };

    void onAudioCallback(double* left, double* right, uint32_t frames);
    size_t snapToZeroCrossing(size_t frame, size_t totalFrames) const;
    void pushUndoSnapshotLocked();
    void applyEdgeMicroFades(Core::AudioBuffer& buffer, bool fadeStart = true, bool fadeEnd = true) const;

    std::atomic<uint32_t> sampleRate{48000};
    uint32_t bufferFrames = 512;
    void* hostWindow = nullptr;

    ASIO::ASIOHost audioOut;
    Core::BufferManager bufferMgr;
    Core::AudioBuffer trackBuffer;
    MasterBus masterBus;

    mutable std::mutex trackMutex;
    std::atomic<bool> playing{false};
    std::atomic<int> noiseMode{0};
    uint32_t rngState = 0x12345678u;
    double pinkB0 = 0.0, pinkB1 = 0.0, pinkB2 = 0.0, pinkB3 = 0.0, pinkB4 = 0.0, pinkB5 = 0.0, pinkB6 = 0.0;
    double greyZ1 = 0.0, greyZ2 = 0.0;
    std::atomic<size_t> playhead{0};
    std::atomic<size_t> selStart{0};
    std::atomic<size_t> selEnd{0};
    std::atomic<size_t> splitFrame{0};
    std::atomic<uint32_t> waveRevision{1};
    std::atomic<float> exportProgress{0.0f};
    std::atomic<int> activePresetSlot{-1};
    std::vector<EditSnapshot> undoStack;
    std::string loadedFilePath;
    std::string loadedFileName = "Internal Mastering Reference (110 Hz Harmonic)";

    std::array<std::atomic<float>, kScopeSize> scopeRing{};
};

}} // namespace HitHand::Master











