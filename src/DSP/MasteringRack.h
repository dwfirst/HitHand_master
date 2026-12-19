#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace HitHand { namespace DSP {

enum RackParamId : int {
    // Module 1: Phase & Elliptical M/S Matrix
    kMsWidth = 0,
    kSideHpfHz,
    kPhaseDeg,
    kMsBalanceDb,
    // Module 2: Passive-Tube Mastering EQ
    kEqSubDb,
    kEqBodyDb,
    kEqPresDb,
    kEqAirDb,
    // Module 3: 3-Band Opto Multicomp
    kCompLow,
    kCompMid,
    kCompHigh,
    kCompMix,
    // Module 4: Iron-Tube Sat & True-Peak Limiter
    kTubeDrive,
    kTapeSat,
    kLimThreshDb,
    kOutTrimDb,
    // Surgical Notch Resonance Filters (Module 2 Slots 5 & 6)
    kNotchLoHz,
    kNotchHiHz,
    kNumRackParams
};

class MasteringRack {
public:
    MasteringRack();
    void setSampleRate(double sr);
    void reset();

    void setParamNormalized(int id, double norm);
    double getParamNormalized(int id) const;
    double getParamPlain(int id) const;

    void setModuleBypass(int modIdx, bool bypass);
    bool isModuleBypassed(int modIdx) const;

    // Routing toggles
    void setRouteMsAfterEq(bool v) { routeMsAfterEq.store(v, std::memory_order_release); }
    bool isRouteMsAfterEq() const { return routeMsAfterEq.load(std::memory_order_acquire); }

    void setRouteSatBeforeComp(bool v) { routeSatBeforeComp.store(v, std::memory_order_release); }
    bool isRouteSatBeforeComp() const { return routeSatBeforeComp.load(std::memory_order_acquire); }

    void setRouteMsLimLink(bool v) { routeMsLimLink.store(v, std::memory_order_release); }
    bool isRouteMsLimLink() const { return routeMsLimLink.load(std::memory_order_acquire); }

    void processStereo(double* left, double* right, uint32_t frames);
    double getGainReductionDb() const { return gainReductionDb.load(std::memory_order_relaxed); }
    double getBandGrDb(int band) const { return (band >= 0 && band < 3) ? bandGrDb[band].load(std::memory_order_relaxed) : 0.0; }

private:
    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double tb0 = 1.0, tb1 = 0.0, tb2 = 0.0, ta1 = 0.0, ta2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        void reset() { z1 = z2 = 0.0; }
        void snapTarget() { b0 = tb0; b1 = tb1; b2 = tb2; a1 = ta1; a2 = ta2; }
        double process(double x) {
            double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        double processSmooth(double x, double k = 0.002) {
            b0 += (tb0 - b0) * k; b1 += (tb1 - b1) * k; b2 += (tb2 - b2) * k;
            a1 += (ta1 - a1) * k; a2 += (ta2 - a2) * k;
            return process(x);
        }
    };

    void updateCoefficients();
    void processMsMatrix(double& l, double& r);
    void processTubeTechEq(double& l, double& r);
    void processOptoMulticomp(double& l, double& r);
    void processManleyStage(double& l, double& r, double& maxGr);

    double sampleRate = 48000.0;
    std::array<std::atomic<double>, kNumRackParams> params{};
    std::array<std::atomic<bool>, 4> modBypass{};
    std::atomic<bool> routeMsAfterEq{false};
    std::atomic<bool> routeSatBeforeComp{false};
    std::atomic<bool> routeMsLimLink{false};
    std::atomic<double> gainReductionDb{0.0};
    std::array<std::atomic<double>, 3> bandGrDb{};

    // Module 1 DSP states
    Biquad sideHpf1{}, sideHpf2{};
    Biquad apfL{}, apfR{};
    double lastSideHz = -1.0;
    double lastPhaseDeg = -999.0;

    // Module 2 DSP states
    Biquad eqSubL{}, eqSubR{}, eqDipL{}, eqDipR{};
    Biquad eqBodyL{}, eqBodyR{}, eqPresL{}, eqPresR{}, eqAirL{}, eqAirR{};
    Biquad notchLoL{}, notchLoR{}, notchHiL{}, notchHiR{};
    double lastSub = -999.0, lastBody = -999.0, lastPres = -999.0, lastAir = -999.0;
    double lastNotchLo = -999.0, lastNotchHi = -999.0;

    // Module 3 Crossover + Opto Envelope states
    Biquad xoverLowL{}, xoverLowR{}, xoverHighL{}, xoverHighR{};
    double envLow = 0.0, envMid = 0.0, envHigh = 0.0;

    // Module 4 Limiter states
    double limEnvL = 1.0, limEnvR = 1.0;
};

}} // namespace HitHand::DSP

