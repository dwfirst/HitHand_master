#pragma once
#include "../DSP/EQ3Band.h"
#include "../DSP/Fader.h"
#include "../VST3/VST3Host.h"
#include <atomic>
#include <cstdint>

namespace HitHand { namespace Master {

class MasterBus {
public:
    struct Config {
        double sampleRate = 48000.0;
        uint32_t bufferFrames = 512;
    };

    MasterBus() = default;
    ~MasterBus() = default;

    void init(const Config& cfg);
    void processStereo(double* left, double* right, uint32_t frames);

    DSP::EQ3Band& getEQ() { return eq; }
    const DSP::EQ3Band& getEQ() const { return eq; }

    DSP::Fader& getFader() { return fader; }
    const DSP::Fader& getFader() const { return fader; }

    VST3::VST3Host& getVST3() { return vst3; }
    const VST3::VST3Host& getVST3() const { return vst3; }

    void setMono(bool enable) { monoEnabled.store(enable, std::memory_order_release); }
    bool isMono() const { return monoEnabled.load(std::memory_order_acquire); }

    void setDim(bool enable) { dimEnabled.store(enable, std::memory_order_release); }
    bool isDim() const { return dimEnabled.load(std::memory_order_acquire); }

    double getPeakLeft() const { return peakL.load(std::memory_order_acquire); }
    double getPeakRight() const { return peakR.load(std::memory_order_acquire); }
    double getCorrelation() const { return phaseCorr.load(std::memory_order_acquire); }

private:
    Config config{};
    DSP::EQ3Band eq;
    DSP::Fader fader;
    VST3::VST3Host vst3;

    std::atomic<bool> monoEnabled{false};
    std::atomic<bool> dimEnabled{false};
    std::atomic<double> peakL{0.0};
    std::atomic<double> peakR{0.0};
    std::atomic<double> phaseCorr{1.0};
};

}} // namespace HitHand::Master
