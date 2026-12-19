#pragma once
#include <span>
#include <functional>
#include <atomic>

namespace HitHand { namespace Master {

// Мастер-шина с 3-полосным EQ, фейдером и VST3 слотами
class MasterBus {
public:
    struct Config {
        double sampleRate = 48000.0;
        uint32_t bufferFrames = 512;
        bool useASIO = true;
    };

    MasterBus();
    ~MasterBus();

    void init(const Config& config);
    void shutdown();

    // Старт/стоп
    bool start();
    void stop();
    void process(float* buffer, uint32_t frames);

    // EQ управление
    void setLowShelf(float freq, float gain);
    void setMidBell(float freq, float gain, float q = 0.8f);
    void setHighShelf(float freq, float gain);
    void bypassEQ(bool enable);

    // Фейдер
    void setFaderVolume(float db);
    float getFaderVolume() const { return faderVolume; }
    void updatePeakHold(double level);
    float getPeakHold() const { return peakHold; }

    // VST3 слоты
    void addVST3Slot(std::unique_ptr<IAudioProcessor>&& processor);
    void setVST3Bypass(uint32_t index, bool bypass);
    void processVST3Chain(float* buffer, uint32_t frames);

    // DIM (-20 dB)
    void setDim(bool enable);
    float getDim() const { return dim ? -20.0f : 1.0f; }

private:
    void applyEQ(double* buffer, uint32_t frames);
    void applyFader(float* buffer, uint32_t frames);
    void applyVST3Chain(float* buffer, uint32_t frames);

    Config config{};
    
    // EQ параметры
    struct EQParams {
        float lowFreq = 40.0f;
        float lowGain = 0.0f;
        float midFreq = 2500.0f;
        float midGain = 0.0f;
        float midQ = 0.8f;
        float highFreq = 14000.0f;
        float highGain = 0.0f;
    } eqParams;

    bool eqBypass = false;
    
    // Фейдер
    float faderVolume = 0.0f;
    float peakHold = 0.0f;
    float peakDecay = 0.98f; // Сглаживание пиков
    
    // DIM
    bool dim = false;

    // VST3 слоты
    std::vector<std::unique_ptr<IAudioProcessor>> vst3Slots;
};

}} // namespace HitHand::Master