#pragma once
#include <array>
#include <cstdint>

namespace HitHand { namespace DSP {

class EQ3Band {
public:
    enum class BandType { LOW_SHELF, MID_BELL, HIGH_SHELF };

    struct Band {
        BandType type = BandType::LOW_SHELF;
        double frequency = 40.0;
        double gainDb = 0.0;
        double q = 0.8;
    };

    EQ3Band();

    void setLowShelf(double freq, double gainDb);
    void setMidBell(double freq, double gainDb, double q = 0.8);
    void setHighShelf(double freq, double gainDb);

    double getLowGain() const { return bands[0].gainDb; }
    double getMidGain() const { return bands[1].gainDb; }
    double getHighGain() const { return bands[2].gainDb; }

    void setBypass(bool enable) { bypassEnabled = enable; }
    bool isBypassed() const { return bypassEnabled; }

    void reset();
    void processStereo(double sampleRate, double* left, double* right, uint32_t frames);

private:
    struct BiquadState {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1L = 0.0, z2L = 0.0;
        double z1R = 0.0, z2R = 0.0;
    };

    void updateCoefficients(double sampleRate);

    std::array<Band, 3> bands;
    std::array<BiquadState, 3> filters;
    double cachedSampleRate = 0.0;
    bool dirty = true;
    bool bypassEnabled = false;
};

}} // namespace HitHand::DSP
