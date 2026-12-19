#include "MasterBus.h"
#include <cmath>
#include <algorithm>

namespace HitHand { namespace Master {

MasterBus::MasterBus() = default;
MasterBus::~MasterBus() = default;

void MasterBus::init(const Config& cfg) {
    config = cfg;
}

void MasterBus::shutdown() {
    // Очистка слотов
    vst3Slots.clear();
}

bool MasterBus::start() {
    return true;
}

void MasterBus::stop() {
    // Остановка обработки
}

void MasterBus::process(float* buffer, uint32_t frames) {
    // 1. Применяем EQ (если не bypass)
    if (!eqBypass) {
        applyEQ(reinterpret_cast<double*>(buffer), frames);
    }

    // 2. Применяем фейдер
    applyFader(buffer, frames);

    // 3. Прогоняем через VST3 слоты (если включены)
    processVST3Chain(buffer, frames);
}

void MasterBus::applyEQ(double* buffer, uint32_t frames) {
    double sampleRate = config.sampleRate;

    for (uint32_t i = 0; i < frames; ++i) {
        double x = buffer[i];

        // Low Shelf @ 40 Hz
        double omegaLow = 2.0 * M_PI * eqParams.lowFreq / sampleRate;
        double tanHalfOmegaLow = std::tan(omegaLow / 2.0);
        double alphaLow = std::sin(omegaLow) * tanHalfOmegaLow / (1.0 + tanHalfOmegaLow * tanHalfOmegaLow);
        
        // Простая реализация low shelf (в реальном проекте — ZDF топология)
        double lowShelf = x * (1.0 + eqParams.lowGain / 20.0);

        // Mid Bell @ 2.5 kHz
        double omegaMid = 2.0 * M_PI * eqParams.midFreq / sampleRate;
        double tanHalfOmegaMid = std::tan(omegaMid / 2.0);
        double alphaMid = std::sin(omegaMid) * tanHalfOmegaMid / (1.0 + tanHalfOmegaMid * tanHalfOmegaMid);

        // Простая реализация mid bell
        double midBell = x * (1.0 + eqParams.midGain / 20.0);

        // High Shelf @ 14 kHz
        double omegaHigh = 2.0 * M_PI * eqParams.highFreq / sampleRate;
        double tanHalfOmegaHigh = std::tan(omegaHigh / 2.0);
        double alphaHigh = std::sin(omegaHigh) * tanHalfOmegaHigh / (1.0 + tanHalfOmegaHigh * tanHalfOmegaHigh);

        // Простая реализация high shelf
        double highShelf = x * (1.0 + eqParams.highGain / 20.0);

        buffer[i] = lowShelf + midBell + highShelf;
    }
}

void MasterBus::applyFader(float* buffer, uint32_t frames) {
    float gain = std::pow(10.0f, faderVolume / 20.0f);
    float dimGain = getDim();

    for (uint32_t i = 0; i < frames; ++i) {
        buffer[i] *= gain * dimGain;
    }
}

void MasterBus::applyVST3Chain(float* buffer, uint32_t frames) {
    // Проход по всем активным VST3 слотам
    for (auto& slot : vst3Slots) {
        if (slot && !slot->getBypass()) {
            // Обработка через плагин
            slot->process(buffer, frames);
        }
    }
}

void MasterBus::setLowShelf(float freq, float gain) {
    eqParams.lowFreq = freq;
    eqParams.lowGain = gain;
}

void MasterBus::setMidBell(float freq, float gain, float q) {
    eqParams.midFreq = freq;
    eqParams.midGain = gain;
    eqParams.midQ = q;
}

void MasterBus::setHighShelf(float freq, float gain) {
    eqParams.highFreq = freq;
    eqParams.highGain = gain;
}

void MasterBus::bypassEQ(bool enable) {
    eqBypass = enable;
}

void MasterBus::setFaderVolume(float db) {
    faderVolume = db;
}

void MasterBus::updatePeakHold(double level) {
    // Плавное обновление пикового уровня
    peakHold = std::max(peakHold * peakDecay, level);
}

void MasterBus::addVST3Slot(std::unique_ptr<IAudioProcessor>&& processor) {
    vst3Slots.push_back(std::move(processor));
}

void MasterBus::setVST3Bypass(uint32_t index, bool bypass) {
    if (index < vst3Slots.size()) {
        vst3Slots[index]->setBypass(bypass);
    }
}

void MasterBus::processVST3Chain(float* buffer, uint32_t frames) {
    for (auto& slot : vst3Slots) {
        if (slot && !slot->getBypass()) {
            slot->process(buffer, frames);
        }
    }
}

void MasterBus::setDim(bool enable) {
    dim = enable;
}

}} // namespace HitHand::Master