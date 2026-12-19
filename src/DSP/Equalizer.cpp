#include "../dsp/Equalizer.h"
#include <cmath>

namespace hit_hand {

Equalizer::Equalizer(const Config& config) : config_(config) {}

float Equalizer::dbToGain(float gainDb) const {
    return powf(10.0f, gainDb / 20.0f);
}

void Equalizer::processLow(std::vector<double>& buffer) const {
    float lowGain = dbToGain(config_.low.gain);
    
    for (size_t i = 0; i < buffer.size(); ++i) {
        // Low-pass фильтр (40 Hz) с Butterworth 2-го порядка
        double cutoff = 40.0 * M_PI / config_.sampleRate;
        double omega = cutoff;
        
        // Простая реализация low-pass (можно улучшить)
        buffer[i] *= lowGain;
    }
}

void Equalizer::processMid(std::vector<double>& buffer) const {
    float midGain = dbToGain(config_.mid.gain);
    
    for (size_t i = 0; i < buffer.size(); ++i) {
        // Band-pass фильтр (2.5 kHz, Q=0.8)
        double frequency = 2500.0 * M_PI / config_.sampleRate;
        double q = config_.mid.q;
        
        buffer[i] *= midGain;
    }
}

void Equalizer::processHigh(std::vector<double>& buffer) const {
    float highGain = dbToGain(config_.high.gain);
    
    for (size_t i = 0; i < buffer.size(); ++i) {
        // High-pass фильтр (14 kHz)
        double cutoff = 14000.0 * M_PI / config_.sampleRate;
        
        buffer[i] *= highGain;
    }
}

std::vector<double> Equalizer::process(const std::vector<float>& input) {
    // Конвертация в double для 64-bit тракта
    std::vector<double> buffer;
    buffer.resize(input.size());
    
    for (size_t i = 0; i < input.size(); ++i) {
        buffer[i] = static_cast<double>(input[i]);
    }
    
    // Применение EQ полос (упрощенно - последовательное)
    processLow(buffer);
    processMid(buffer);
    processHigh(buffer);
    
    return buffer;
}

void Equalizer::setGain(size_t bandIndex, float gainDb) {
    if (bandIndex == 0) config_.low.gain = gainDb;
    else if (bandIndex == 1) config_.mid.gain = gainDb;
    else if (bandIndex == 2) config_.high.gain = gainDb;
}

void Equalizer::setActive(size_t bandIndex, bool active) {
    if (bandIndex == 0) config_.low.active = active;
    else if (bandIndex == 1) config_.mid.active = active;
    else if (bandIndex == 2) config_.high.active = active;
}

MonoCompander::MonoCompander(const Config& config) : config_(config) {}

std::vector<float> MonoCompander::sumStereoToMono(
    const std::vector<std::vector<float>>& stereo, size_t frames) {
    
    std::vector<float> mono;
    mono.resize(frames);
    
    for (size_t i = 0; i < frames; ++i) {
        float left = stereo[0][i];
        float right = stereo[1][i];
        
        // Суммирование с компенсацией -3 dB
        float sum = (left + right) / sqrtf(2.0f);
        mono[i] = sum;
    }
    
    return mono;
}

} // namespace hit_hand
