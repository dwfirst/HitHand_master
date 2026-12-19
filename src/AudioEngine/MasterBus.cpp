#include "MasterBus.h"
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace HitHand { namespace Master {

namespace {
void makePeak(double sr, double freq, double gainDb, double q, auto& bq) {
    double A = std::pow(10.0, gainDb / 40.0);
    double w0 = 2.0 * M_PI * freq / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW / (2.0 * q);
    double a0 = 1.0 + alpha / A;
    bq.b0 = (1.0 + alpha * A) / a0;
    bq.b1 = (-2.0 * cosW) / a0;
    bq.b2 = (1.0 - alpha * A) / a0;
    bq.a1 = (-2.0 * cosW) / a0;
    bq.a2 = (1.0 - alpha / A) / a0;
}

void makeHighShelf(double sr, double freq, double gainDb, double slope, auto& bq) {
    double A = std::pow(10.0, gainDb / 40.0);
    double w0 = 2.0 * M_PI * std::min(freq, sr * 0.45) / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW * 0.5 * std::sqrt((A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0);
    double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
    double a0 = (A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha;
    bq.b0 = (A * ((A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha)) / a0;
    bq.b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cosW)) / a0;
    bq.b2 = (A * ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha)) / a0;
    bq.a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cosW)) / a0;
    bq.a2 = ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
}
} // namespace

MasterBus::MasterBus() {
    setSampleRate(48000.0);
}

void MasterBus::updateMr4Filters(double sr) {
    // Edifier MR4 Spinorama / Klippel NFS flat reference correction curve
    makePeak(sr, 52.0,    +3.2, 1.4, calL[0]); // Sub-bass extension
    makePeak(sr, 135.0,   -2.1, 2.2, calL[1]); // Desk / cabinet mid-bass resonance
    makePeak(sr, 3050.0,  +2.6, 2.4, calL[2]); // Crossover dip fill (honest midrange)
    makePeak(sr, 5500.0,  -1.5, 2.8, calL[3]); // Tweeter presence peak tame
    makeHighShelf(sr, 11800.0, -2.2, 0.75, calL[4]); // Top-end air neutralization

    for (size_t i = 0; i < 5; ++i) {
        calL[i].reset();
        calR[i] = calL[i];
    }
}

void MasterBus::setSampleRate(double sr) {
    eq.setSampleRate(sr);
    fader.setSampleRate(sr);
    rack.setSampleRate(sr);
    updateMr4Filters(sr > 8000.0 ? sr : 48000.0);
}

void MasterBus::process(double* left, double* right, uint32_t frames) {
    if (!left || !right || frames == 0) return;

    eq.processStereo(left, right, frames);
    rack.processStereo(left, right, frames);
    fader.processStereo(left, right, frames);

    bool isM = mono.load(std::memory_order_acquire);
    bool isD = dim.load(std::memory_order_acquire);
    bool isCal = mr4Cal.load(std::memory_order_acquire);
    double dimGain = isD ? 0.1 : 1.0;

    double maxL = 0.0, maxR = 0.0, maxMid = 0.0, maxSide = 0.0;
    double sumLR = 0.0, sumL2 = 0.0, sumR2 = 0.0;

    for (uint32_t i = 0; i < frames; ++i) {
        double l = left[i] * dimGain;
        double r = right[i] * dimGain;
        if (isM) {
            double m = 0.7071067811865475 * (l + r);
            l = m;
            r = m;
        }
        if (isCal) {
            for (size_t f = 0; f < 5; ++f) {
                l = calL[f].process(l);
                r = calR[f].process(r);
            }
            // -3.2 dB headroom trim so +3.2 dB sub boost never clips DAC
            l *= 0.69183;
            r *= 0.69183;
        }
        left[i] = l;
        right[i] = r;

        double mid = 0.5 * (l + r);
        double side = 0.5 * (l - r);
        maxL = std::max(maxL, std::abs(l));
        maxR = std::max(maxR, std::abs(r));
        maxMid = std::max(maxMid, std::abs(mid));
        maxSide = std::max(maxSide, std::abs(side));

        sumLR += l * r;
        sumL2 += l * l;
        sumR2 += r * r;
    }

    double prevL = peakLeft.load(std::memory_order_relaxed);
    double prevR = peakRight.load(std::memory_order_relaxed);
    double prevM = peakMid.load(std::memory_order_relaxed);
    double prevS = peakSide.load(std::memory_order_relaxed);
    peakLeft.store(std::max(maxL, prevL * 0.88), std::memory_order_relaxed);
    peakRight.store(std::max(maxR, prevR * 0.88), std::memory_order_relaxed);
    peakMid.store(std::max(maxMid, prevM * 0.88), std::memory_order_relaxed);
    peakSide.store(std::max(maxSide, prevS * 0.88), std::memory_order_relaxed);

    double denom = std::sqrt(sumL2 * sumR2);
    double corr = (denom > 1e-18) ? std::clamp(sumLR / denom, -1.0, 1.0) : 1.0;
    double prevC = correlation.load(std::memory_order_relaxed);
    correlation.store(prevC * 0.8 + corr * 0.2, std::memory_order_relaxed);
}

}} // namespace HitHand::Master
