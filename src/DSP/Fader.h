#pragma once
#include <algorithm>
#include <cmath>

namespace HitHand { namespace DSP {

struct FaderSettings {
    double minDb = -60.0;
    double maxDb = 6.0;
    double stepDb = 0.5;
};

class Fader {
public:
    using Settings = FaderSettings;

    explicit Fader(const Settings& s = Settings{}) : settings(s) {}

    void setVolumeDb(double db) {
        volumeDb = std::clamp(db, settings.minDb, settings.maxDb);
    }

    double getVolumeDb() const { return volumeDb; }

    double getLinearGain() const {
        if (volumeDb <= settings.minDb + 1e-6) return 0.0;
        return std::pow(10.0, volumeDb / 20.0);
    }

    void updatePeak(double linearLevel) {
        double absLevel = std::abs(linearLevel);
        if (absLevel > peakHold) {
            peakHold = absLevel;
        } else {
            peakHold *= 0.96;
        }
    }

    double getPeakLinear() const { return peakHold; }

    double getPeakDb() const {
        if (peakHold < 1e-9) return -90.0;
        return 20.0 * std::log10(peakHold);
    }

private:
    double volumeDb = 0.0;
    double peakHold = 0.0;
    Settings settings{};
};

}} // namespace HitHand::DSP
