#include "EQ3Band.h"
#include <cmath>

namespace HitHand { namespace DSP {

EQ3Band::EQ3Band() {
    bands[0] = { BandType::LOW_SHELF, 85.0, 0.0, 0.78 };
    bands[1] = { BandType::MID_BELL, 2200.0, 0.0, 1.1 };
    bands[2] = { BandType::HIGH_SHELF, 8500.0, 0.0, 0.78 };
}

void EQ3Band::setLowShelf(double freq, double gainDb) {
    bands[0].frequency = freq;
    bands[0].gainDb = gainDb;
    dirty = true;
}

void EQ3Band::setMidBell(double freq, double gainDb, double q) {
    bands[1].frequency = freq;
    bands[1].gainDb = gainDb;
    bands[1].q = q;
    dirty = true;
}

void EQ3Band::setHighShelf(double freq, double gainDb) {
    bands[2].frequency = freq;
    bands[2].gainDb = gainDb;
    dirty = true;
}

void EQ3Band::reset() {
    for (auto& f : filters) {
        f.z1L = f.z2L = f.z1R = f.z2R = 0.0;
    }
}

void EQ3Band::updateCoefficients(double sampleRate) {
    if (sampleRate <= 0.0) return;
    for (size_t i = 0; i < 3; ++i) {
        const auto& b = bands[i];
        auto& f = filters[i];

        if (std::abs(b.gainDb) < 1e-4) {
            f.b0 = 1.0; f.b1 = 0.0; f.b2 = 0.0;
            f.a1 = 0.0; f.a2 = 0.0;
            continue;
        }

        double A = std::pow(10.0, b.gainDb / 40.0);
        double w0 = 2.0 * M_PI * b.frequency / sampleRate;
        double cosW0 = std::cos(w0);
        double sinW0 = std::sin(w0);
        double alpha = sinW0 / (2.0 * b.q);
        double a0 = 1.0;

        if (b.type == BandType::LOW_SHELF) {
            double beta = std::sqrt((A * A + 1.0) / 1.0 - (A - 1.0) * (A - 1.0));
            a0 = (A + 1.0) + (A - 1.0) * cosW0 + beta * sinW0;
            f.b0 = (A * ((A + 1.0) - (A - 1.0) * cosW0 + beta * sinW0)) / a0;
            f.b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cosW0)) / a0;
            f.b2 = (A * ((A + 1.0) - (A - 1.0) * cosW0 - beta * sinW0)) / a0;
            f.a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cosW0)) / a0;
            f.a2 = ((A + 1.0) + (A - 1.0) * cosW0 - beta * sinW0) / a0;
        } else if (b.type == BandType::MID_BELL) {
            a0 = 1.0 + alpha / A;
            f.b0 = (1.0 + alpha * A) / a0;
            f.b1 = (-2.0 * cosW0) / a0;
            f.b2 = (1.0 - alpha * A) / a0;
            f.a1 = (-2.0 * cosW0) / a0;
            f.a2 = (1.0 - alpha / A) / a0;
        } else {
            double beta = std::sqrt((A * A + 1.0) / 1.0 - (A - 1.0) * (A - 1.0));
            a0 = (A + 1.0) - (A - 1.0) * cosW0 + beta * sinW0;
            f.b0 = (A * ((A + 1.0) + (A - 1.0) * cosW0 + beta * sinW0)) / a0;
            f.b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cosW0)) / a0;
            f.b2 = (A * ((A + 1.0) + (A - 1.0) * cosW0 - beta * sinW0)) / a0;
            f.a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cosW0)) / a0;
            f.a2 = ((A + 1.0) - (A - 1.0) * cosW0 - beta * sinW0) / a0;
        }
    }
    cachedSampleRate = sampleRate;
    dirty = false;
}

void EQ3Band::processStereo(double sampleRate, double* left, double* right, uint32_t frames) {
    if (bypassEnabled) return;
    if (dirty || cachedSampleRate != sampleRate) {
        updateCoefficients(sampleRate);
    }

    for (uint32_t n = 0; n < frames; ++n) {
        double xL = left[n];
        double xR = right[n];

        for (size_t i = 0; i < 3; ++i) {
            auto& f = filters[i];
            double yL = f.b0 * xL + f.z1L;
            f.z1L = f.b1 * xL - f.a1 * yL + f.z2L;
            f.z2L = f.b2 * xL - f.a2 * yL;
            xL = yL;

            double yR = f.b0 * xR + f.z1R;
            f.z1R = f.b1 * xR - f.a1 * yR + f.z2R;
            f.z2R = f.b2 * xR - f.a2 * yR;
            xR = yR;
        }

        left[n] = xL;
        right[n] = xR;
    }
}

}} // namespace HitHand::DSP




