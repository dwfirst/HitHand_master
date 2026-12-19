#pragma once
#include <array>
#include <cmath>

namespace HitHand { namespace DSP {

// 3-полосный mastering EQ с ZDF топологией и сохранением фазы
class EQ3Band {
public:
    enum class BandType { LOW_SHELF, MID_BELL, HIGH_SHELF };

    struct Band {
        BandType type = BandType::LOW_SHELF;
        float frequency = 0.0f;    // Hz
        float gain = 0.0f;         // dB
        float q = 0.7f;            // Q factor
    };

    EQ3Band();

    void setLowShelf(float freq, float gain);
    void setMidBell(float freq, float gain, float q = 0.8f);
    void setHighShelf(float freq, float gain);

    void process(double sampleRate, double* in, double* out, uint32_t frames);

    // True Bypass — сигнал проходит без фильтрации
    void bypass(bool enable);

private:
    std::array<Band, 3> bands{
        {
            {BandType::LOW_SHELF, 40.0f, 0.0f},
            {BandType::MID_BELL, 2500.0f, 0.0f, 0.8f},
            {BandType::HIGH_SHELF, 14000.0f, 0.0f}
        }
    };

    bool bypassEnabled = false;
};

}} // namespace HitHand::DSP
