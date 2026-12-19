#include "MasterBus.h"
#include <algorithm>
#include <cmath>

namespace HitHand { namespace Master {

void MasterBus::init(const Config& cfg) {
    config = cfg;
    eq.reset();
    vst3.init();
}

void MasterBus::processStereo(double* left, double* right, uint32_t frames) {
    if (!left || !right || frames == 0) return;

    vst3.processStereo(left, right, frames);
    eq.processStereo(config.sampleRate, left, right, frames);

    const bool mono = monoEnabled.load(std::memory_order_acquire);
    const double dimGain = dimEnabled.load(std::memory_order_acquire) ? 0.1 : 1.0;
    const double faderGain = fader.getLinearGain();
    const double totalGain = faderGain * dimGain;

    double maxL = 0.0;
    double maxR = 0.0;
    double sumLR = 0.0;
    double sumLL = 0.0;
    double sumRR = 0.0;

    for (uint32_t i = 0; i < frames; ++i) {
        double l = left[i];
        double r = right[i];

        if (mono) {
            double m = (l + r) * 0.7071067811865475;
            l = m;
            r = m;
        }

        l *= totalGain;
        r *= totalGain;

        left[i] = l;
        right[i] = r;

        double absL = std::abs(l);
        double absR = std::abs(r);
        if (absL > maxL) maxL = absL;
        if (absR > maxR) maxR = absR;

        sumLR += l * r;
        sumLL += l * l;
        sumRR += r * r;
    }

    fader.updatePeak(std::max(maxL, maxR));
    double prevL = peakL.load(std::memory_order_relaxed);
    double prevR = peakR.load(std::memory_order_relaxed);
    peakL.store(std::max(maxL, prevL * 0.88), std::memory_order_release);
    peakR.store(std::max(maxR, prevR * 0.88), std::memory_order_release);

    double denom = std::sqrt(sumLL * sumRR);
    double corr = (denom > 1e-12) ? std::clamp(sumLR / denom, -1.0, 1.0) : 1.0;
    phaseCorr.store(corr, std::memory_order_release);
}

}} // namespace HitHand::Master
