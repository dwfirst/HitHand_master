#include "MasterBus.h"
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace HitHand { namespace Master {

namespace {
template <typename T>
void makePeak(double sr, double freq, double gainDb, double q, T& bq) {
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

template <typename T>
void makeHighShelf(double sr, double freq, double gainDb, double slope, T& bq) {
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

template <typename T>
void makeHighPass(double sr, double freq, double q, T& bq) {
    double w0 = 2.0 * M_PI * std::clamp(freq, 10.0, sr * 0.45) / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW / (2.0 * q);
    double a0 = 1.0 + alpha;
    bq.b0 = ((1.0 + cosW) * 0.5) / a0;
    bq.b1 = (-(1.0 + cosW)) / a0;
    bq.b2 = ((1.0 + cosW) * 0.5) / a0;
    bq.a1 = (-2.0 * cosW) / a0;
    bq.a2 = (1.0 - alpha) / a0;
}
template <typename T>
void makeBandPass(double sr, double freq, double q, T& bq) {
    double f = std::clamp(freq, 20.0, sr * 0.45);
    double w0 = 2.0 * M_PI * f / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW / (2.0 * q);
    double a0 = 1.0 + alpha;
    bq.b0 = alpha / a0;
    bq.b1 = 0.0;
    bq.b2 = -alpha / a0;
    bq.a1 = (-2.0 * cosW) / a0;
    bq.a2 = (1.0 - alpha) / a0;
}
} // namespace

MasterBus::MasterBus() { setSampleRate(48000.0); }

void MasterBus::init(const Config& cfg) { setSampleRate(cfg.sampleRate); }

void MasterBus::updateMr4Filters(double sr) {
    makePeak(sr, 52.0,    +3.2, 1.4, calL[0]);
    makePeak(sr, 135.0,   -2.1, 2.2, calL[1]);
    makePeak(sr, 3050.0,  +2.6, 2.4, calL[2]);
    makePeak(sr, 5500.0,  -1.5, 2.8, calL[3]);
    makeHighShelf(sr, 11800.0, -2.2, 0.75, calL[4]);
    for (size_t i = 0; i < 5; ++i) {
        calL[i].reset();
        calR[i] = calL[i];
    }
}

void MasterBus::updateKWeighting(double sr) {
    // ITU-R BS.1770 K-Weighting Pre-Filter (+4dB High Shelf @ 1681Hz + 38Hz High-Pass)
    makeHighShelf(sr, 1681.97, 4.0, 0.707, kwShelfL);
    makeHighPass(sr, 38.13, 0.50, kwHpfL);
    kwShelfL.reset(); kwHpfL.reset();
    kwShelfR = kwShelfL; kwHpfR = kwHpfL;
}

void MasterBus::setSampleRate(double sr) {
    currentSampleRate = (sr > 8000.0) ? sr : 48000.0;
    eq.reset();
    rack.setSampleRate(currentSampleRate);
    updateMr4Filters(currentSampleRate);
    updateKWeighting(currentSampleRate);
}

void MasterBus::processStereo(double* left, double* right, uint32_t frames) {
    if (!left || !right || frames == 0) return;

    eq.processStereo(currentSampleRate, left, right, frames);
    rack.processStereo(left, right, frames);

    double soloHz = eqSoloFreqHz.load(std::memory_order_acquire);
    if (soloHz > 15.0) {
        if (std::abs(soloHz - lastSoloFreq) > 0.5) {
            lastSoloFreq = soloHz;
            makeBandPass(currentSampleRate, soloHz, 2.4, soloBpf1L);
            makeBandPass(currentSampleRate, soloHz, 2.4, soloBpf1R);
            makeBandPass(currentSampleRate, soloHz, 2.4, soloBpf2L);
            makeBandPass(currentSampleRate, soloHz, 2.4, soloBpf2R);
        }
        for (uint32_t i = 0; i < frames; ++i) {
            left[i]  = soloBpf2L.process(soloBpf1L.process(left[i])) * 2.2;
            right[i] = soloBpf2R.process(soloBpf1R.process(right[i])) * 2.2;
        }
    } else if (lastSoloFreq > 0.0) {
        lastSoloFreq = 0.0;
        soloBpf1L.reset(); soloBpf1R.reset();
        soloBpf2L.reset(); soloBpf2R.reset();
    }

    bool isM = mono.load(std::memory_order_acquire);
    bool isD = dim.load(std::memory_order_acquire);
    bool isCal = mr4Cal.load(std::memory_order_acquire);
    double gain = fader.getLinearGain() * (isD ? 0.1 : 1.0);

    double maxL = 0.0, maxR = 0.0, maxMid = 0.0, maxSide = 0.0;
    double sumLR = 0.0, sumL2 = 0.0, sumR2 = 0.0;
    double blockSq = 0.0, blockKwSq = 0.0;

    for (uint32_t i = 0; i < frames; ++i) {
        double l = left[i] * gain;
        double r = right[i] * gain;
        if (isM) {
            double m = 0.7071067811865475 * (l + r);
            l = m;
            r = m;
        }

        // Measure pre-calibration true master telemetry (RMS, LUFS, Punch, Energy)
        blockSq += 0.5 * (l * l + r * r);
        double kwL = kwHpfL.process(kwShelfL.process(l));
        double kwR = kwHpfR.process(kwShelfR.process(r));
        blockKwSq += (kwL * kwL + kwR * kwR);

        if (isCal) {
            for (size_t f = 0; f < 5; ++f) {
                l = calL[f].process(l);
                r = calR[f].process(r);
            }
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

    // Studio 400ms ITU-R BS.1770 Momentary Integration + Smooth Peak Hold (no erratic jumping)
    double dt = static_cast<double>(frames) / currentSampleRate;
    double alpha400ms = 1.0 - std::exp(-dt / 0.40);
    double alphaPeak  = 1.0 - std::exp(-dt / 0.65);

    double meanSq = blockSq / static_cast<double>(frames);
    double meanKw = blockKwSq / static_cast<double>(frames);
    smoothRmsPower += alpha400ms * (meanSq - smoothRmsPower);
    smoothKwPower  += alpha400ms * (meanKw - smoothKwPower);

    double peakMax = std::max(maxL, maxR);
    if (peakMax > smoothPeakHold) smoothPeakHold = peakMax;
    else smoothPeakHold += alphaPeak * (peakMax - smoothPeakHold);

    double rmsVal = (smoothRmsPower > 1e-12) ? (10.0 * std::log10(smoothRmsPower)) : -60.0;
    double lufsVal = (smoothKwPower > 1e-12) ? (-0.691 + 10.0 * std::log10(smoothKwPower)) : -60.0;
    double peakDbVal = (smoothPeakHold > 1e-9) ? (20.0 * std::log10(smoothPeakHold)) : -60.0;

    double targetCrest = std::clamp(peakDbVal - rmsVal, 0.0, 24.0);
    double targetEnergy = std::clamp((rmsVal + 36.0) / 32.0 * 100.0, 0.0, 100.0);
    smoothPunch  += alpha400ms * (targetCrest - smoothPunch);
    smoothEnergy += alpha400ms * (targetEnergy - smoothEnergy);

    rmsDb.store(rmsVal, std::memory_order_relaxed);
    lufsDb.store(lufsVal, std::memory_order_relaxed);
    punchDb.store(smoothPunch, std::memory_order_relaxed);
    energyPct.store(smoothEnergy, std::memory_order_relaxed);
}

}template <typename T>
void makeBandPass(double sr, double freq, double q, T& bq) {
    double f = std::clamp(freq, 20.0, sr * 0.45);
    double w0 = 2.0 * M_PI * f / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW / (2.0 * q);
    double a0 = 1.0 + alpha;
    bq.b0 = alpha / a0;
    bq.b1 = 0.0;
    bq.b2 = -alpha / a0;
    bq.a1 = (-2.0 * cosW) / a0;
    bq.a2 = (1.0 - alpha) / a0;
}
} // namespace HitHand::Master


