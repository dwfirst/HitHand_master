#pragma once
#include <cmath>

namespace HitHand { namespace DSP {

// Консольный фейдер с логарифмической шкалой
class Fader {
public:
    struct Settings {
        float minDb = -20.0f;   // -∞
        float maxDb = 6.0f;     // +6 dB
        float stepDb = 0.5f;    // Шаг ручек
        float peakHoldDb = 3.0f; // Пиковый уровень для индикации
    };

    Fader(const Settings& settings = {});

    void setVolume(float db);
    float getVolume() const { return volume; }
    float getPeakHold() const { return peakHold; }
    void updatePeak(double level);

private:
    float volume = 0.0f;
    float peakHold = 0.0f;
    Settings settings{};

    double dbToGain(float db) const;
};

}} // namespace HitHand::DSP
