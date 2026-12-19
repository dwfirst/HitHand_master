#pragma once
#include "../DSP/EQ3Band.h"
#include "../DSP/Fader.h"
#include "../DSP/MasteringRack.h"
#include <array>
#include <atomic>
#include <cstdint>

namespace HitHand { namespace Master {

class MasterBus {
public:
    struct Config {
        double sampleRate = 48000.0;
        uint32_t bufferFrames = 4096;
    };

    MasterBus();
    void init(const Config& cfg);
    void setSampleRate(double sr);
    void processStereo(double* left, double* right, uint32_t frames);

    DSP::EQ3Band& getEQ() { return eq; }
    const DSP::EQ3Band& getEQ() const { return eq; }

    DSP::Fader& getFader() { return fader; }
    const DSP::Fader& getFader() const { return fader; }

    DSP::MasteringRack& getRack() { return rack; }
    const DSP::MasteringRack& getRack() const { return rack; }

    void setMono(bool m) { mono.store(m, std::memory_order_release); }
    bool isMono() const { return mono.load(std::memory_order_acquire); }

    void setDim(bool d) { dim.store(d, std::memory_order_release); }
    bool isDim() const { return dim.load(std::memory_order_acquire); }

    void setEqSoloFreq(double hz) { eqSoloFreqHz.store(hz, std::memory_order_release); }
    double getEqSoloFreq() const { return eqSoloFreqHz.load(std::memory_order_acquire); }
    void setMr4Cal(bool c) { if (c != mr4Cal.load(std::memory_order_acquire)) { for (size_t i = 0; i < 5; ++i) { calL[i].reset(); calR[i].reset(); } } mr4Cal.store(c, std::memory_order_release); }
    bool isMr4Cal() const { return mr4Cal.load(std::memory_order_acquire); }

    double getPeakLeft() const { return peakLeft.load(std::memory_order_relaxed); }
    double getPeakRight() const { return peakRight.load(std::memory_order_relaxed); }
    double getPeakMid() const { return peakMid.load(std::memory_order_relaxed); }
    double getPeakSide() const { return peakSide.load(std::memory_order_relaxed); }
    double getCorrelation() const { return correlation.load(std::memory_order_relaxed); }

    double getRmsDb() const { return rmsDb.load(std::memory_order_relaxed); }
    double getLufs() const { return lufsDb.load(std::memory_order_relaxed); }
    double getPunchDb() const { return punchDb.load(std::memory_order_relaxed); }
    double getEnergyPct() const { return energyPct.load(std::memory_order_relaxed); }

private:
    struct CalBiquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        void reset() { z1 = z2 = 0.0; }
        double process(double x) {
            double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void updateMr4Filters(double sr);
    void updateKWeighting(double sr);

    double currentSampleRate = 48000.0;
    DSP::EQ3Band eq;
    DSP::Fader fader;
    DSP::MasteringRack rack;
    std::atomic<bool> mono{false};
    std::atomic<bool> dim{false};
    std::atomic<bool> mr4Cal{false};
    std::array<CalBiquad, 5> calL{};
    std::array<CalBiquad, 5> calR{};
    CalBiquad kwShelfL{}, kwShelfR{}, kwHpfL{}, kwHpfR{};
    CalBiquad soloBpf1L{}, soloBpf1R{}, soloBpf2L{}, soloBpf2R{};
    std::atomic<double> eqSoloFreqHz{0.0};
    double lastSoloFreq = 0.0;

    std::atomic<double> peakLeft{0.0};
    std::atomic<double> peakRight{0.0};
    std::atomic<double> peakMid{0.0};
    std::atomic<double> peakSide{0.0};
    std::atomic<double> correlation{1.0};

    std::atomic<double> rmsDb{-60.0};
    std::atomic<double> lufsDb{-60.0};
    std::atomic<double> punchDb{0.0};
    std::atomic<double> energyPct{0.0};
    double smoothKwPower = 1e-9;
    double smoothRmsPower = 1e-9;
    double smoothPeakHold = 1e-9;
    double smoothPunch = 8.0;
    double smoothEnergy = 0.0;
};

}} // namespace HitHand::Master



