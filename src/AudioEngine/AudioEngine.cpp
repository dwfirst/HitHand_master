#include "AudioEngine.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace HitHand { namespace Master {

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init(uint32_t sr, uint32_t frames) {
    sampleRate = sr;
    bufferFrames = frames;

    MasterBus::Config busCfg{};
    busCfg.sampleRate = static_cast<double>(sampleRate);
    busCfg.bufferFrames = bufferFrames;
    masterBus.init(busCfg);

    loadTestSignal();

    ASIO::ASIOHost::Config outCfg{};
    outCfg.sampleRate = sampleRate;
    outCfg.bufferFrames = bufferFrames;
    outCfg.channels = 2;
    auto drivers = ASIO::ASIOHost::enumerateAsioDrivers();
    outCfg.driverIndex = drivers.empty() ? -1 : 0;

    if (!audioOut.init(outCfg)) return false;
    audioOut.setCallback([this](double* l, double* r, uint32_t f) {
        onAudioCallback(l, r, f);
    });
    return audioOut.start();
}

bool AudioEngine::selectAudioDriver(int driverIndex) {
    ASIO::ASIOHost::Config outCfg{};
    outCfg.sampleRate = sampleRate;
    outCfg.bufferFrames = bufferFrames;
    outCfg.channels = 2;
    outCfg.driverIndex = driverIndex;
    if (!audioOut.init(outCfg)) return false;
    audioOut.setCallback([this](double* l, double* r, uint32_t f) {
        onAudioCallback(l, r, f);
    });
    return audioOut.start();
}

void AudioEngine::shutdown() {
    playing.store(false, std::memory_order_release);
    audioOut.shutdown();
}

void AudioEngine::play() {
    playing.store(true, std::memory_order_release);
}

void AudioEngine::pause() {
    playing.store(false, std::memory_order_release);
}

void AudioEngine::stop() {
    playing.store(false, std::memory_order_release);
    playhead.store(0, std::memory_order_release);
}

void AudioEngine::togglePlay() {
    bool cur = playing.load(std::memory_order_acquire);
    playing.store(!cur, std::memory_order_release);
}

void AudioEngine::loadTestSignal() {
    std::lock_guard<std::mutex> lock(trackMutex);
    bufferMgr.generateTestTone(trackBuffer, 110.0, 12.0, sampleRate);
    playhead.store(0, std::memory_order_release);
    loadedFileName = "Internal Mastering Reference (110 Hz Harmonic)";
}

bool AudioEngine::loadFile(const std::string& path) {
    Core::AudioBuffer loaded;
    if (!bufferMgr.loadWAV(path, loaded)) return false;
    uint32_t newSr = loaded.sampleRate;
    {
        std::lock_guard<std::mutex> lock(trackMutex);
        trackBuffer = std::move(loaded);
        sampleRate = newSr;
        playhead.store(0, std::memory_order_release);
        loadedFileName = std::filesystem::u8path(path).filename().u8string();
    }
    MasterBus::Config busCfg{};
    busCfg.sampleRate = static_cast<double>(newSr);
    busCfg.bufferFrames = bufferFrames;
    masterBus.getEQ().reset();
    ASIO::ASIOHost::Config outCfg{};
    outCfg.sampleRate = newSr;
    outCfg.bufferFrames = bufferFrames;
    outCfg.channels = 2;
    auto drivers = ASIO::ASIOHost::enumerateAsioDrivers();
    outCfg.driverIndex = drivers.empty() ? -1 : 0;
    audioOut.init(outCfg);
    audioOut.setCallback([this](double* l, double* r, uint32_t f) { onAudioCallback(l, r, f); });
    audioOut.start();
    return true;
}

bool AudioEngine::saveMasterFile(const std::string& path) {
    Core::AudioBuffer rendered;
    {
        std::lock_guard<std::mutex> lock(trackMutex);
        rendered = trackBuffer;
    }
    if (rendered.frames() == 0) return false;

    DSP::EQ3Band offlineEq = masterBus.getEQ();
    offlineEq.reset();
    offlineEq.processStereo(rendered.sampleRate, rendered.left.data(), rendered.right.data(), static_cast<uint32_t>(rendered.frames()));

    const bool mono = masterBus.isMono();
    const double dimGain = masterBus.isDim() ? 0.1 : 1.0;
    const double totalGain = masterBus.getFader().getLinearGain() * dimGain;

    for (size_t i = 0; i < rendered.frames(); ++i) {
        double l = rendered.left[i];
        double r = rendered.right[i];
        if (mono) {
            double m = (l + r) * 0.7071067811865475;
            l = m;
            r = m;
        }
        rendered.left[i] = l * totalGain;
        rendered.right[i] = r * totalGain;
    }

    return bufferMgr.saveWAV24(path, rendered, true);
}

void AudioEngine::setPlayhead(size_t frame) {
    size_t total = getTotalFrames();
    if (total == 0) {
        playhead.store(0, std::memory_order_release);
        return;
    }
    playhead.store(std::min(frame, total - 1), std::memory_order_release);
}

size_t AudioEngine::getTotalFrames() const {
    std::lock_guard<std::mutex> lock(trackMutex);
    return trackBuffer.frames();
}

void AudioEngine::copyWaveformPeaks(std::vector<float>& outMin, std::vector<float>& outMax, size_t numBins) const {
    outMin.assign(numBins, 0.0f);
    outMax.assign(numBins, 0.0f);
    if (numBins == 0) return;

    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = trackBuffer.frames();
    if (total == 0) return;

    for (size_t b = 0; b < numBins; ++b) {
        size_t start = (b * total) / numBins;
        size_t end = ((b + 1) * total) / numBins;
        if (end <= start) end = std::min(start + 1, total);

        double mn = 0.0;
        double mx = 0.0;
        for (size_t i = start; i < end; ++i) {
            double s = 0.5 * (trackBuffer.left[i] + trackBuffer.right[i]);
            if (s < mn) mn = s;
            if (s > mx) mx = s;
        }
        outMin[b] = static_cast<float>(mn);
        outMax[b] = static_cast<float>(mx);
    }
}

void AudioEngine::copyScopeData(std::array<float, kScopeSize>& outScope) const {
    for (size_t i = 0; i < kScopeSize; ++i) {
        outScope[i] = scopeRing[i].load(std::memory_order_relaxed);
    }
}

void AudioEngine::onAudioCallback(double* left, double* right, uint32_t frames) {
    if (!playing.load(std::memory_order_acquire)) {
        masterBus.processStereo(left, right, frames);
        for (size_t i = 0; i < kScopeSize; ++i) {
            scopeRing[i].store(0.0f, std::memory_order_relaxed);
        }
        return;
    }

    if (trackMutex.try_lock()) {
        const size_t total = trackBuffer.frames();
        size_t pos = playhead.load(std::memory_order_acquire);
        if (total > 0) {
            for (uint32_t i = 0; i < frames; ++i) {
                if (pos >= total) pos = 0;
                left[i] = trackBuffer.left[pos];
                right[i] = trackBuffer.right[pos];
                ++pos;
            }
            playhead.store(pos, std::memory_order_release);
        }
        trackMutex.unlock();
    }

    masterBus.processStereo(left, right, frames);

    size_t step = std::max<size_t>(1, frames / kScopeSize);
    for (size_t i = 0; i < kScopeSize; ++i) {
        size_t idx = std::min<size_t>(i * step, frames - 1);
        float monoVal = static_cast<float>(0.5 * (left[idx] + right[idx]));
        scopeRing[i].store(monoVal, std::memory_order_relaxed);
    }
}

}} // namespace HitHand::Master


