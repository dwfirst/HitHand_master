#include "AudioEngine.h"
#include <algorithm>
#include <chrono>

namespace HitHand { namespace Master {

AudioEngine::~AudioEngine() {
    shutdown();
}

void AudioEngine::init(const Config& cfg) {
    config = cfg;
    buffer.resize(config.bufferFrames);
}

void AudioEngine::shutdown() {
    stop();
}

bool AudioEngine::start() {
    if (state.load(std::memory_order_acquire) != State::STOPPED) return false;
    state.store(State::RUNNING, std::memory_order_release);
    scheduleProcessing();
    return true;
}

void AudioEngine::stop() {
    state.store(State::STOPPED, std::memory_order_release);
}

void AudioEngine::pause() {
    state.store(State::PAUSED, std::memory_order_release);
}

void AudioEngine::resume() {
    state.store(State::RUNNING, std::memory_order_release);
    scheduleProcessing();
}

void AudioEngine::setProcessCallback(ProcessCallback callback) {
    processCallback = std::move(callback);
}

void AudioEngine::scheduleProcessing() {
    processingScheduled = true;
}

void AudioEngine::processAudio(float* buffer, uint32_t frames) {
    // 1. Конвертация из ASIO (24-bit int) в 64-bit float
    // 2. Применение DSP (EQ, Fader, VST3)
    // 3. Отдача в callback
    auto& buf = const_cast<std::span<float>&>(buffer);
    if (processCallback) {
        processCallback(buf, frames);
    }
}

}} // namespace HitHand::Master
