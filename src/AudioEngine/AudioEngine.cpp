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
    outCfg.driverIndex = -1;

    if (!audioOut.init(outCfg)) return false;
    audioOut.setCallback([this](double* l, double* r, uint32_t f) {
        onAudioCallback(l, r, f);
    });
    return audioOut.start();
}

bool AudioEngine::selectAudioDriver(int driverIndex, void* hostHwnd) { if (hostHwnd) hostWindow = hostHwnd;
    ASIO::ASIOHost::Config outCfg{};
    outCfg.sampleRate = sampleRate;
    outCfg.bufferFrames = bufferFrames;
    outCfg.channels = 2;
    outCfg.driverIndex = driverIndex; outCfg.sysHwnd = hostWindow;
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
    waveRevision.fetch_add(1, std::memory_order_release);
}

void AudioEngine::togglePlay() {
    bool cur = playing.load(std::memory_order_acquire);
    playing.store(!cur, std::memory_order_release);
}

void AudioEngine::loadTestSignal() {
    std::lock_guard<std::mutex> lock(trackMutex);
    bufferMgr.generateTestTone(trackBuffer, 110.0, 12.0, sampleRate);
    playhead.store(0, std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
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
    waveRevision.fetch_add(1, std::memory_order_release);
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
    outCfg.driverIndex = -1;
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
    waveRevision.fetch_add(1, std::memory_order_release);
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
    int nMode = noiseMode.load(std::memory_order_acquire);
    bool isPlay = playing.load(std::memory_order_acquire);

    for (uint32_t i = 0; i < frames; ++i) {
        left[i] = 0.0;
        right[i] = 0.0;
    }

    if (isPlay && trackMutex.try_lock()) {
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

    // Reference Calibration Noise Generators (1 = Pink Noise -3dB/oct, 2 = Grey Equal-Loudness Noise)
    if (nMode == 1 || nMode == 2) {
        for (uint32_t i = 0; i < frames; ++i) {
            rngState ^= rngState << 13;
            rngState ^= rngState >> 17;
            rngState ^= rngState << 5;
            double white = (static_cast<int32_t>(rngState) / 2147483648.0);

            // Paul Kellet accurate pink noise filter
            pinkB0 = 0.99886 * pinkB0 + white * 0.0555179;
            pinkB1 = 0.99332 * pinkB1 + white * 0.0750759;
            pinkB2 = 0.96900 * pinkB2 + white * 0.1538520;
            pinkB3 = 0.86650 * pinkB3 + white * 0.3104856;
            pinkB4 = 0.55000 * pinkB4 + white * 0.5329522;
            pinkB5 = -0.7616 * pinkB5 - white * 0.0168980;
            double pink = (pinkB0 + pinkB1 + pinkB2 + pinkB3 + pinkB4 + pinkB5 + pinkB6 + white * 0.5362) * 0.032;
            pinkB6 = white * 0.115926;

            double sig = pink;
            if (nMode == 2) {
                // Inverse Fletcher-Munson contour (scoop 2.8kHz presence, boost sub & air)
                double hp = white - greyZ1;
                greyZ1 = 0.82 * greyZ1 + 0.18 * white;
                greyZ2 = 0.985 * greyZ2 + 0.015 * white;
                sig = (greyZ2 * 1.65 + hp * 0.42 + pink * 0.35) * 0.14;
            }
            left[i] += sig;
            right[i] += sig;
        }
    }

    if (!isPlay && nMode == 0) {
        masterBus.processStereo(left, right, frames);
        for (size_t i = 0; i < kScopeSize; ++i) {
            scopeRing[i].store(0.0f, std::memory_order_relaxed);
        }
        return;
    }

    masterBus.processStereo(left, right, frames);

    // Store true interleaved stereo [L, R, L, R...] into 1024-sample ring buffer for real FFT & M/S Goniometer
    constexpr size_t pairs = kScopeSize / 2;
    if (frames >= pairs) {
        size_t offset = frames - pairs;
        for (size_t p = 0; p < pairs; ++p) {
            scopeRing[p * 2].store(static_cast<float>(left[offset + p]), std::memory_order_relaxed);
            scopeRing[p * 2 + 1].store(static_cast<float>(right[offset + p]), std::memory_order_relaxed);
        }
    } else {
        size_t shift = frames * 2;
        for (size_t i = 0; i + shift < kScopeSize; ++i) {
            scopeRing[i].store(scopeRing[i + shift].load(std::memory_order_relaxed), std::memory_order_relaxed);
        }
        size_t base = kScopeSize - shift;
        for (uint32_t f = 0; f < frames; ++f) {
            scopeRing[base + f * 2].store(static_cast<float>(left[f]), std::memory_order_relaxed);
            scopeRing[base + f * 2 + 1].store(static_cast<float>(right[f]), std::memory_order_relaxed);
        }
    }
}







void AudioEngine::setSelection(size_t startFrame, size_t endFrame) {
    if (startFrame > endFrame) std::swap(startFrame, endFrame);
    selStart.store(startFrame, std::memory_order_release);
    selEnd.store(endFrame, std::memory_order_release);
}

void AudioEngine::trimToSelection() {
    std::lock_guard<std::mutex> lock(trackMutex);
    size_t total = trackBuffer.frames();
    if (total < 32) return;
    size_t s = std::min(selStart.load(std::memory_order_acquire), total);
    size_t e = std::min(selEnd.load(std::memory_order_acquire), total);
    if (e <= s + 16) {
        size_t ph = std::min(playhead.load(std::memory_order_acquire), total);
        if (ph > 16 && ph < total - 16) { s = ph; e = total; }
        else return;
    }
    if (undoStack.size() >= 20) undoStack.erase(undoStack.begin());
    undoStack.push_back(trackBuffer);
    Core::AudioBuffer trimmed;
    trimmed.sampleRate = trackBuffer.sampleRate;
    trimmed.channels = trackBuffer.channels;
    trimmed.resize(e - s);
    for (size_t i = s; i < e; ++i) {
        trimmed.left[i - s] = trackBuffer.left[i];
        trimmed.right[i - s] = trackBuffer.right[i];
    }
    trackBuffer = std::move(trimmed);
    playhead.store(0, std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
    selStart.store(0, std::memory_order_release);
    selEnd.store(0, std::memory_order_release);
    splitFrame.store(0, std::memory_order_release);
}

void AudioEngine::splitAtPlayhead() {
    std::lock_guard<std::mutex> lock(trackMutex);
    size_t total = trackBuffer.frames();
    size_t pos = std::min(playhead.load(std::memory_order_acquire), total);
    if (pos < 16 || pos >= total - 16) return;
    splitFrame.store(pos, std::memory_order_release);
    selStart.store(pos, std::memory_order_release);
    selEnd.store(total, std::memory_order_release);
}

void AudioEngine::applyFadeIn() {
    std::lock_guard<std::mutex> lock(trackMutex);
    size_t total = trackBuffer.frames();
    if (total < 16) return;
    size_t s = std::min(selStart.load(std::memory_order_acquire), total);
    size_t e = std::min(selEnd.load(std::memory_order_acquire), total);
    if (e <= s + 16) {
        size_t ph = std::min(playhead.load(std::memory_order_acquire), total);
        s = 0;
        e = (ph > 32) ? ph : std::min<size_t>(total, sampleRate * 2);
    }
    if (undoStack.size() >= 20) undoStack.erase(undoStack.begin());
    undoStack.push_back(trackBuffer);
    size_t len = e - s;
    for (size_t i = 0; i < len; ++i) {
        double g = static_cast<double>(i) / static_cast<double>(len);
        g = g * g;
        trackBuffer.left[s + i] *= g;
        trackBuffer.right[s + i] *= g;
    }
    waveRevision.fetch_add(1, std::memory_order_release);
}

void AudioEngine::applyFadeOut() {
    std::lock_guard<std::mutex> lock(trackMutex);
    size_t total = trackBuffer.frames();
    if (total < 16) return;
    size_t s = std::min(selStart.load(std::memory_order_acquire), total);
    size_t e = std::min(selEnd.load(std::memory_order_acquire), total);
    if (e <= s + 16) {
        size_t ph = std::min(playhead.load(std::memory_order_acquire), total);
        e = total;
        s = (ph > 32 && ph < total - 32) ? ph : ((total > sampleRate * 2) ? (total - sampleRate * 2) : 0);
    }
    if (undoStack.size() >= 20) undoStack.erase(undoStack.begin());
    undoStack.push_back(trackBuffer);
    size_t len = e - s;
    for (size_t i = 0; i < len; ++i) {
        double g = 1.0 - (static_cast<double>(i) / static_cast<double>(len));
        g = g * g;
        trackBuffer.left[s + i] *= g;
        trackBuffer.right[s + i] *= g;
    }
    waveRevision.fetch_add(1, std::memory_order_release);
}

void AudioEngine::undoEdit() {
    std::lock_guard<std::mutex> lock(trackMutex);
    if (undoStack.empty()) return;
    trackBuffer = std::move(undoStack.back());
    undoStack.pop_back();
    playhead.store(0, std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
    selStart.store(0, std::memory_order_release);
    selEnd.store(0, std::memory_order_release);
    splitFrame.store(0, std::memory_order_release);
}

}} // namespace HitHand::Master






