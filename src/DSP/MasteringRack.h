#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace HitHand { namespace DSP {

enum RackParam : int {
    // Module 1: Phase & Mid/Side Matrix
    kMsWidth = 0,     // -0.25 (-25%) .. 2.40 (240%), default 1.0 (100%)
    kSideHpfHz,       // 15.0 .. 310.0 Hz (Analog Elliptical Mono Maker)
    kPhaseDeg,        // -180.0 .. +180.0 deg (All-pass phase rotation)
    kMsBalanceDb,     // -6.0 .. +6.0 dB (Side vs Mid trim)

    // Module 2: Tube-Tech Mastering EQ
    kEqSubDb,         // -6.0 .. +6.0 dB @ 47 Hz (Pultec/Tube-Tech contour)
    kEqBodyDb,        // -6.0 .. +6.0 dB @ 300 Hz (Warm tube bell)
    kEqPresDb,        // -6.0 .. +6.0 dB @ 3800 Hz (Proportional-Q presence)
    kEqAirDb,         // -6.0 .. +6.0 dB @ 15700 Hz (Silk air shelf)

    // Module 3: 3-Band Opto Multicomp
    kCompLow,         // 0.0 .. 1.0
    kCompMid,         // 0.0 .. 1.0
    kCompHigh,        // 0.0 .. 1.0
    kCompMix,         // 0.0 .. 1.0 (Parallel blend, default 1.0)

    // Module 4: Manley Tube Saturator & True-Peak Limiter
    kTubeDrive,       // 0.0 .. 1.0 (12AU7 asymmetric tube harmonics)
    kTapeSat,         // 0.0 .. 1.0 (Nickel transformer iron saturation)
    kLimThreshDb,     // -12.0 .. 0.0 dB (True-Peak ceiling/drive)
    kOutTrimDb,       // -6.0 .. +6.0 dB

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

    // Routing toggles:
    // routeMsAfterEq: false = M/S -> EQ, true = EQ -> M/S
    // routeSatBeforeComp: false = COMP -> MANLEY, true = MANLEY -> COMP
    // routeMsLimLink: false = Stereo Linked Limiter, true = M/S Independent Limiter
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
        void snapTarget() { b0 = tb0; b1 = tb1; b2 = tb2; a1 = ta1; a2 = ta2; }
        double processSmooth(double x, double k = 0.002) {
            b0 += (tb0 - b0) * k; b1 += (tb1 - b1) * k; b2 += (tb2 - b2) * k;
            a1 += (ta1 - a1) * k; a2 += (ta2 - a2) * k;
            return process(x);
        }
        double z1 = 0.0, z2 = 0.0;
        void reset() { z1 = z2 = 0.0; }
        double process(double x) {
            double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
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

    // Cached parameters for coefficient updates
    double lastSideHz = -1.0, lastPhaseDeg = -999.0;
    double lastSub = -999.0, lastBody = -999.0, lastPres = -999.0, lastAir = -999.0;

    // DSP states
    Biquad sideHpf1, sideHpf2; // 4th-order Linkwitz-Riley elliptical mono maker
    Biquad apfL, apfR;         // All-pass phase rotation
    Biquad eqSubL, eqSubR, eqDipL, eqDipR; // Tube-Tech 47Hz boost + 95Hz complementary dip
    Biquad eqBodyL, eqBodyR, eqPresL, eqPresR, eqAirL, eqAirR;

    // 3-band crossover filters
    Biquad xoverLowL, xoverLowR, xoverHighL, xoverHighR;
    double envLow = 0.0, envMid = 0.0, envHigh = 0.0;
    double limEnvL = 1.0, limEnvR = 1.0;
};

}} // namespace HitHand::DSP


