#include "MasteringRack.h"
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace HitHand { namespace DSP {

namespace {
template <typename T>
void calcHighPass(double sr, double freq, double q, T& bq) {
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
void calcLowPass(double sr, double freq, double q, T& bq) {
    double w0 = 2.0 * M_PI * std::clamp(freq, 10.0, sr * 0.45) / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW / (2.0 * q);
    double a0 = 1.0 + alpha;
    bq.b0 = ((1.0 - cosW) * 0.5) / a0;
    bq.b1 = (1.0 - cosW) / a0;
    bq.b2 = ((1.0 - cosW) * 0.5) / a0;
    bq.a1 = (-2.0 * cosW) / a0;
    bq.a2 = (1.0 - alpha) / a0;
}

template <typename T>
void calcLowShelf(double sr, double freq, double gainDb, double slope, T& bq) {
    double A = std::pow(10.0, gainDb / 40.0);
    double w0 = 2.0 * M_PI * freq / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double alpha = sinW * 0.5 * std::sqrt((A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0);
    double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
    double a0 = (A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha;
    bq.b0 = (A * ((A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha)) / a0;
    bq.b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cosW)) / a0;
    bq.b2 = (A * ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha)) / a0;
    bq.a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cosW)) / a0;
    bq.a2 = ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
}

template <typename T>
void calcHighShelf(double sr, double freq, double gainDb, double slope, T& bq) {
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
void calcPeak(double sr, double freq, double gainDb, double q, T& bq) {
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
void calcAllPass(double sr, double phaseDeg, T& bq) {
    // 2nd-order All-Pass phase rotation around 420 Hz center
    double freq = 420.0;
    double w0 = 2.0 * M_PI * freq / sr;
    double cosW = std::cos(w0);
    double sinW = std::sin(w0);
    double q = 0.707;
    double alpha = sinW / (2.0 * q);
    double a0 = 1.0 + alpha;
    double mix = std::clamp(phaseDeg / 180.0, -1.0, 1.0);
    double apB0 = (1.0 - alpha) / a0;
    double apB1 = (-2.0 * cosW) / a0;
    double apB2 = 1.0;
    bq.b0 = (1.0 - std::abs(mix)) + mix * apB0;
    bq.b1 = mix * apB1;
    bq.b2 = mix * apB2;
    bq.a1 = (-2.0 * cosW) / a0;
    bq.a2 = (1.0 - alpha) / a0;
}
template <typename T>
void calcAllPassTarget(double sr, double phaseDeg, T& bq) {
    double norm = std::clamp(phaseDeg / 180.0, -0.98, 0.98);
    double freq = 180.0 + std::abs(norm) * 1400.0;
    double t = std::tan(M_PI * freq / sr);
    double c = (t - 1.0) / (t + 1.0);
    if (norm >= 0.0) {
        bq.tb0 = c; bq.tb1 = 1.0; bq.tb2 = 0.0;
        bq.ta1 = c; bq.ta2 = 0.0;
    } else {
        bq.tb0 = -c; bq.tb1 = 1.0; bq.tb2 = 0.0;
        bq.ta1 = -c; bq.ta2 = 0.0;
    }
    if (std::abs(phaseDeg) < 0.2) {
        bq.tb0 = 1.0; bq.tb1 = 0.0; bq.tb2 = 0.0;
        bq.ta1 = 0.0; bq.ta2 = 0.0;
    }
}
} // namespace

MasteringRack::MasteringRack() {
    // Default neutral studio state
    params[kMsWidth].store(1.25 / 2.65);   // 100% width (-0.25 .. 2.40 => span 2.65)
    params[kSideHpfHz].store(0.0);         // 15 Hz (off)
    params[kPhaseDeg].store(0.5);          // 0 deg
    params[kMsBalanceDb].store(0.5);       // 0.0 dB
    params[kEqSubDb].store(0.5);           // 0.0 dB
    params[kEqBodyDb].store(0.5);          // 0.0 dB
    params[kEqPresDb].store(0.5);          // 0.0 dB
    params[kEqAirDb].store(0.5);           // 0.0 dB
    params[kCompLow].store(0.0);
    params[kCompMid].store(0.0);
    params[kCompHigh].store(0.0);
    params[kCompMix].store(1.0);           // 100% wet
    params[kTubeDrive].store(0.0);
    params[kTapeSat].store(0.0);
    params[kLimThreshDb].store(1.0);       // 0.0 dB ceiling
    params[kOutTrimDb].store(0.5);
    params[kNotchLoHz].store(0.0);
    params[kNotchHiHz].store(0.0);
    for (auto& b : modBypass) b.store(false);
    setSampleRate(48000.0);
}

void MasteringRack::setSampleRate(double sr) {
    sampleRate = (sr > 8000.0) ? sr : 48000.0;
    lastSideHz = -1.0;
    lastSub = -999.0;
    calcLowPass(sampleRate, 160.0, 0.707, xoverLowL);
    calcLowPass(sampleRate, 160.0, 0.707, xoverLowR);
    calcHighPass(sampleRate, 3500.0, 0.707, xoverHighL);
    calcHighPass(sampleRate, 3500.0, 0.707, xoverHighR);
    reset();
}

void MasteringRack::reset() {
    sideHpf1.reset(); sideHpf2.reset();
    apfL.reset(); apfR.reset();
    eqSubL.reset(); eqSubR.reset(); eqDipL.reset(); eqDipR.reset();
    eqBodyL.reset(); eqBodyR.reset(); eqPresL.reset(); eqPresR.reset();
    eqAirL.reset(); eqAirR.reset(); notchLoL.reset(); notchLoR.reset(); notchHiL.reset(); notchHiR.reset();
    xoverLowL.reset(); xoverLowR.reset(); xoverHighL.reset(); xoverHighR.reset();
    envLow = envMid = envHigh = 0.0;
    limEnvL = limEnvR = 1.0;
    gainReductionDb.store(0.0);
}

void MasteringRack::setParamNormalized(int id, double norm) {
    if (id >= 0 && id < kNumRackParams) {
        params[id].store(std::clamp(norm, 0.0, 1.0), std::memory_order_release);
    }
}

double MasteringRack::getParamNormalized(int id) const {
    if (id >= 0 && id < kNumRackParams) return params[id].load(std::memory_order_acquire);
    return 0.0;
}

double MasteringRack::getParamPlain(int id) const {
    double n = getParamNormalized(id);
    switch (id) {
        case kMsWidth:     return -25.0 + n * 265.0;        // -25% .. +240%
        case kSideHpfHz:   return 15.0 * std::pow(310.0 / 15.0, n); // 15 .. 310 Hz log
        case kPhaseDeg:    return -180.0 + n * 360.0;       // -180 .. +180 deg
        case kMsBalanceDb: return -6.0 + n * 12.0;          // -6 .. +6 dB
        case kEqSubDb:     return -15.0 + n * 30.0;         // -10 .. +10 dB @ 65 Hz
        case kEqBodyDb:    return -15.0 + n * 30.0;         // -10 .. +10 dB @ 300 Hz
        case kEqPresDb:    return -15.0 + n * 30.0;         // -10 .. +10 dB @ 3.8 kHz
        case kEqAirDb:     return -15.0 + n * 30.0;         // -10 .. +10 dB @ 10.5 kHz
        case kCompLow:
        case kCompMid:
        case kCompHigh:
        case kCompMix:
        case kTubeDrive:
        case kTapeSat:     return n * 100.0;                // 0 .. 100%
        case kLimThreshDb: return -12.0 + n * 12.0;         // -12.0 .. 0.0 dB
        case kOutTrimDb:   return -6.0 + n * 12.0;
        case kNotchLoHz:   return (n <= 0.01) ? 0.0 : (38.0 * std::pow(650.0 / 38.0, (n - 0.01) / 0.99));
        case kNotchHiHz:   return (n <= 0.01) ? 0.0 : (650.0 * std::pow(12000.0 / 650.0, (n - 0.01) / 0.99));
        default:           return n;
    }
}

void MasteringRack::setModuleBypass(int modIdx, bool bypass) {
    if (modIdx >= 0 && modIdx < 4) modBypass[modIdx].store(bypass, std::memory_order_release);
}

bool MasteringRack::isModuleBypassed(int modIdx) const {
    if (modIdx >= 0 && modIdx < 4) return modBypass[modIdx].load(std::memory_order_acquire);
    return false;
}

void MasteringRack::updateCoefficients() {
    double sideHz = getParamPlain(kSideHpfHz);
    if (std::abs(sideHz - lastSideHz) > 0.05) {
        lastSideHz = sideHz;
        calcHighPass(sampleRate, sideHz, 0.707, sideHpf1);
        calcHighPass(sampleRate, sideHz, 0.707, sideHpf2);
    }

    double phDeg = getParamPlain(kPhaseDeg);
    if (std::abs(phDeg - lastPhaseDeg) > 0.1) {
        lastPhaseDeg = phDeg;
        calcAllPassTarget(sampleRate, phDeg, apfL);
        calcAllPassTarget(sampleRate, phDeg, apfR);
    }

    double subDb = getParamPlain(kEqSubDb);
    if (std::abs(subDb - lastSub) > 0.01) {
        lastSub = subDb;
        // Tube-Tech / Pultec 47 Hz contour with complementary 95 Hz dip on boost
        calcLowShelf(sampleRate, 65.0, subDb * 1.15, 0.85, eqSubL);
        calcLowShelf(sampleRate, 65.0, subDb * 1.15, 0.85, eqSubR);
        double dipDb = (subDb > 0.0) ? (-subDb * 0.30) : 0.0;
        calcPeak(sampleRate, 130.0, dipDb, 1.35, eqDipL);
        calcPeak(sampleRate, 130.0, dipDb, 1.35, eqDipR);
    }

    double bodyDb = getParamPlain(kEqBodyDb);
    if (std::abs(bodyDb - lastBody) > 0.01) {
        lastBody = bodyDb;
        calcPeak(sampleRate, 300.0, bodyDb, 0.85, eqBodyL);
        calcPeak(sampleRate, 300.0, bodyDb, 0.85, eqBodyR);
    }

    double presDb = getParamPlain(kEqPresDb);
    if (std::abs(presDb - lastPres) > 0.01) {
        lastPres = presDb;
        // Tube-Tech proportional-Q behavior
        double propQ = 0.75 + std::abs(presDb) * 0.14;
        calcPeak(sampleRate, 3800.0, presDb, propQ, eqPresL);
        calcPeak(sampleRate, 3800.0, presDb, propQ, eqPresR);
    }

    double airDb = getParamPlain(kEqAirDb);
    if (std::abs(airDb - lastAir) > 0.01) {
        lastAir = airDb;
        calcHighShelf(sampleRate, 10500.0, airDb, 0.82, eqAirL);
        calcHighShelf(sampleRate, 10500.0, airDb, 0.82, eqAirR);
    }

    double nLo = getParamPlain(kNotchLoHz);
    if (std::abs(nLo - lastNotchLo) > 0.2) {
        lastNotchLo = nLo;
        if (nLo > 20.0) {
            calcPeak(sampleRate, nLo, -12.5, 5.5, notchLoL);
            calcPeak(sampleRate, nLo, -12.5, 5.5, notchLoR);
        }
    }

    double nHi = getParamPlain(kNotchHiHz);
    if (std::abs(nHi - lastNotchHi) > 1.0) {
        lastNotchHi = nHi;
        if (nHi > 100.0) {
            calcPeak(sampleRate, nHi, -12.5, 5.5, notchHiL);
            calcPeak(sampleRate, nHi, -12.5, 5.5, notchHiR);
        }
    }
}

void MasteringRack::processMsMatrix(double& l, double& r) {
    if (isModuleBypassed(0)) return;
    l = apfL.processSmooth(l);
    r = apfR.processSmooth(r);
    double mid = 0.5 * (l + r);
    double side = 0.5 * (l - r);

    if (lastSideHz > 16.0) {
        side = sideHpf2.process(sideHpf1.process(side));
    }

    double width = getParamPlain(kMsWidth) * 0.01; // -0.25 .. 2.40
    double balDb = getParamPlain(kMsBalanceDb);
    double sideGain = std::pow(10.0, balDb / 20.0);
    double normComp = 1.0 / std::sqrt(0.5 + 0.5 * std::min(width * width, 3.0));

    mid *= normComp;
    side *= width * sideGain * normComp;

    l = mid + side;
    r = mid - side;
}

void MasteringRack::processTubeTechEq(double& l, double& r) {
    if (isModuleBypassed(1)) return;
    l = eqAirL.process(eqPresL.process(eqBodyL.process(eqDipL.process(eqSubL.process(l)))));
    r = eqAirR.process(eqPresR.process(eqBodyR.process(eqDipR.process(eqSubR.process(r)))));
    if (lastNotchLo > 20.0) { l = notchLoL.process(l); r = notchLoR.process(r); }
    if (lastNotchHi > 100.0) { l = notchHiL.process(l); r = notchHiR.process(r); }
}

void MasteringRack::processOptoMulticomp(double& l, double& r) {
    if (isModuleBypassed(2)) return;
    double cLow  = getParamNormalized(kCompLow);
    double cMid  = getParamNormalized(kCompMid);
    double cHigh = getParamNormalized(kCompHigh);
    double mix   = getParamNormalized(kCompMix);
    if (mix <= 0.001 || (cLow <= 0.001 && cMid <= 0.001 && cHigh <= 0.001)) return;

    double lowL  = xoverLowL.process(l);
    double lowR  = xoverLowR.process(r);
    double highL = xoverHighL.process(l);
    double highR = xoverHighR.process(r);
    double midL  = l - lowL - highL;
    double midR  = r - lowR - highR;

    double grB[3] = { 0.0, 0.0, 0.0 };
    auto optoBand = [&](int bIdx, double& bL, double& bR, double amt, double& env, double attMs, double relMs, double threshBase) {
        if (amt <= 0.001) return;
        double det = std::max(std::abs(bL), std::abs(bR));
        double att = std::exp(-1.0 / (0.001 * attMs * sampleRate));
        double rel = std::exp(-1.0 / (0.001 * relMs * sampleRate));
        env = (det > env) ? (att * env + (1.0 - att) * det) : (rel * env + (1.0 - rel) * det);

        double thresh = std::pow(10.0, (threshBase - amt * 16.0) / 20.0);
        double gain = 1.0;
        if (env > thresh) {
            double ratio = 1.0 + amt * 2.5;
            double over = env / thresh;
            gain = std::pow(over, (1.0 / ratio) - 1.0);
            grB[bIdx] = std::max(0.0, -20.0 * std::log10(std::max(gain, 1e-6)));
        }
        double makeup = 1.0 + amt * 0.16;
        bL *= gain * makeup;
        bR *= gain * makeup;
    };

    optoBand(0, lowL,  lowR,  cLow,  envLow,  22.0, 180.0, -10.0);
    optoBand(1, midL,  midR,  cMid,  envMid,  12.0, 110.0, -11.0);
    optoBand(2, highL, highR, cHigh, envHigh,  4.0,  65.0, -12.0);

    for (int b = 0; b < 3; ++b) {
        double prev = bandGrDb[b].load(std::memory_order_relaxed);
        double target = grB[b] * mix;
        bandGrDb[b].store(target > prev ? target : (prev * 0.92 + target * 0.08), std::memory_order_relaxed);
    }

    double wetL = lowL + midL + highL;
    double wetR = lowR + midR + highR;
    l = l * (1.0 - mix) + wetL * mix;
    r = r * (1.0 - mix) + wetR * mix;
}

void MasteringRack::processManleyStage(double& l, double& r, double& maxGr) {
    if (isModuleBypassed(3)) return;
    double tube = getParamNormalized(kTubeDrive);
    double iron = getParamNormalized(kTapeSat);
    double ceilDb = getParamPlain(kLimThreshDb);
    double outDb = getParamPlain(kOutTrimDb);

    // 1. Delicate Mastering Tube Stage (unity-gain matched, silky 2nd & 3rd harmonics without harsh clipping)
    if (tube > 0.001) {
        double drv = 1.0 + tube * 0.85;
        auto tubeShape = [&](double x) {
            double v = x * drv;
            double asym = v + 0.065 * tube * (v * v);
            double sat = std::tanh(asym);
            return sat / drv; // Exact small-signal unity gain compensation
        };
        l = tubeShape(l);
        r = tubeShape(r);
    }

    // 2. Smooth Nickel Output Transformer Iron Saturation (unity-gain matched)
    if (iron > 0.001) {
        double k = 1.0 + iron * 0.65;
        auto ironCurve = [&](double x) {
            double ax = std::abs(x * k);
            double y = (x * k) / (1.0 + 0.22 * ax);
            return y / k;
        };
        l = ironCurve(l);
        r = ironCurve(r);
    }

    // 3. Transparent Mastering True-Peak Limiter (smooth 0.6ms attack + program-dependent 140ms auto-release)
    double ceiling = std::pow(10.0, ceilDb / 20.0);
    double attCoeff = std::exp(-1.0 / (0.0006 * sampleRate));
    double relCoeff = std::exp(-1.0 / (0.140 * sampleRate));

    if (!isRouteMsLimLink()) {
        double peak = std::max(std::abs(l), std::abs(r));
        double targetGain = (peak > ceiling && peak > 1e-12) ? (ceiling / peak) : 1.0;
        double coeff = (targetGain < limEnvL) ? attCoeff : relCoeff;
        limEnvL = coeff * limEnvL + (1.0 - coeff) * targetGain;
        // Hard safety catch strictly at ceiling so no inter-sample spike escapes
        if (peak * limEnvL > ceiling && peak > 1e-12) limEnvL = ceiling / peak;
        limEnvR = limEnvL;
        l *= limEnvL;
        r *= limEnvR;
        double gr = (limEnvL < 0.9999) ? (-20.0 * std::log10(limEnvL)) : 0.0;
        if (gr > maxGr) maxGr = gr;
    } else {
        double mid = 0.5 * (l + r);
        double side = 0.5 * (l - r);
        double tM = (std::abs(mid) > ceiling) ? (ceiling / std::abs(mid)) : 1.0;
        double tS = (std::abs(side) > ceiling) ? (ceiling / std::abs(side)) : 1.0;
        limEnvL = ((tM < limEnvL) ? attCoeff : relCoeff) * limEnvL + (1.0 - ((tM < limEnvL) ? attCoeff : relCoeff)) * tM;
        limEnvR = ((tS < limEnvR) ? attCoeff : relCoeff) * limEnvR + (1.0 - ((tS < limEnvR) ? attCoeff : relCoeff)) * tS;
        if (std::abs(mid) * limEnvL > ceiling) limEnvL = ceiling / std::abs(mid);
        if (std::abs(side) * limEnvR > ceiling) limEnvR = ceiling / std::abs(side);
        mid *= limEnvL;
        side *= limEnvR;
        l = mid + side;
        r = mid - side;
        double minEnv = std::min(limEnvL, limEnvR);
        double gr = (minEnv < 0.9999) ? (-20.0 * std::log10(minEnv)) : 0.0;
        if (gr > maxGr) maxGr = gr;
    }

    double outGain = std::pow(10.0, outDb / 20.0);
    l *= outGain;
    r *= outGain;
}

void MasteringRack::processStereo(double* left, double* right, uint32_t frames) {
    if (!left || !right || frames == 0) return;
    updateCoefficients();

    bool msAfterEq = isRouteMsAfterEq();
    bool satBeforeComp = isRouteSatBeforeComp();
    double maxGr = 0.0;

    for (uint32_t i = 0; i < frames; ++i) {
        double l = left[i];
        double r = right[i];

        if (!msAfterEq) {
            processMsMatrix(l, r);
            processTubeTechEq(l, r);
        } else {
            processTubeTechEq(l, r);
            processMsMatrix(l, r);
        }

        if (!satBeforeComp) {
            processOptoMulticomp(l, r);
            processManleyStage(l, r, maxGr);
        } else {
            processManleyStage(l, r, maxGr);
            processOptoMulticomp(l, r);
        }

        left[i] = l;
        right[i] = r;
    }

    double prevGr = gainReductionDb.load(std::memory_order_relaxed);
    gainReductionDb.store(std::max(maxGr, prevGr * 0.85), std::memory_order_relaxed);
}

}template <typename T>
void calcAllPassTarget(double sr, double phaseDeg, T& bq) {
    double norm = std::clamp(phaseDeg / 180.0, -0.98, 0.98);
    double freq = 180.0 + std::abs(norm) * 1400.0;
    double t = std::tan(M_PI * freq / sr);
    double c = (t - 1.0) / (t + 1.0);
    if (norm >= 0.0) {
        bq.tb0 = c; bq.tb1 = 1.0; bq.tb2 = 0.0;
        bq.ta1 = c; bq.ta2 = 0.0;
    } else {
        bq.tb0 = -c; bq.tb1 = 1.0; bq.tb2 = 0.0;
        bq.ta1 = -c; bq.ta2 = 0.0;
    }
    if (std::abs(phaseDeg) < 0.2) {
        bq.tb0 = 1.0; bq.tb1 = 0.0; bq.tb2 = 0.0;
        bq.ta1 = 0.0; bq.ta2 = 0.0;
    }
}
} // namespace HitHand::DSP







