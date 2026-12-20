#ifdef _WIN32
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#else
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <cstdlib>
#define fopen_s(file, path, mode) ((*(file) = std::fopen((path), (mode))) == nullptr ? errno : 0)
#define fscanf_s std::fscanf
#define _countof(array) (sizeof(array) / sizeof((array)[0]))
#endif
#include "AudioEngine.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <limits>
#include <memory>
#include <cstdio>
#include <cerrno>

namespace HitHand { namespace Master {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr size_t kMaxUndoStates = 20;

#ifdef __APPLE__
bool loadMacAudioFile(const std::string& path, Core::AudioBuffer& output) {
    const auto url = CFURLCreateFromFileSystemRepresentation(
        kCFAllocatorDefault, reinterpret_cast<const UInt8*>(path.data()), path.size(), false);
    if (!url) return false;
    ExtAudioFileRef file = nullptr;
    OSStatus status = ExtAudioFileOpenURL(url, &file);
    CFRelease(url);
    if (status != noErr || !file) return false;

    AudioStreamBasicDescription source{};
    UInt32 size = sizeof(source);
    status = ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileDataFormat, &size, &source);
    AudioStreamBasicDescription client{};
    client.mSampleRate = source.mSampleRate;
    client.mFormatID = kAudioFormatLinearPCM;
    client.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    client.mChannelsPerFrame = 2;
    client.mFramesPerPacket = 1;
    client.mBitsPerChannel = 32;
    client.mBytesPerFrame = 2 * sizeof(float);
    client.mBytesPerPacket = client.mBytesPerFrame;
    if (status == noErr)
        status = ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(client), &client);
    SInt64 length = 0;
    size = sizeof(length);
    if (status == noErr)
        status = ExtAudioFileGetProperty(file, kExtAudioFileProperty_FileLengthFrames, &size, &length);
    if (status != noErr || length <= 0 || static_cast<uint64_t>(length) > SIZE_MAX / 2) {
        ExtAudioFileDispose(file);
        return false;
    }

    output.sampleRate = static_cast<uint32_t>(client.mSampleRate);
    output.channels = 2;
    output.resize(static_cast<size_t>(length));
    std::vector<float> interleaved(output.frames() * 2);
    AudioBufferList buffers{};
    buffers.mNumberBuffers = 1;
    buffers.mBuffers[0].mNumberChannels = 2;
    buffers.mBuffers[0].mDataByteSize = static_cast<UInt32>(interleaved.size() * sizeof(float));
    buffers.mBuffers[0].mData = interleaved.data();
    UInt32 frames = static_cast<UInt32>(std::min<size_t>(output.frames(), UINT32_MAX));
    status = ExtAudioFileRead(file, &frames, &buffers);
    ExtAudioFileDispose(file);
    if (status != noErr || frames == 0) return false;
    output.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        output.left[i] = interleaved[i * 2];
        output.right[i] = interleaved[i * 2 + 1];
    }
    return true;
}

bool writeMacAudioFile(const std::string& path, int preset, uint32_t rate,
                       const std::vector<double>& left, const std::vector<double>& right) {
    const auto url = CFURLCreateFromFileSystemRepresentation(
        kCFAllocatorDefault, reinterpret_cast<const UInt8*>(path.data()), path.size(), false);
    if (!url) return false;
    const bool mp3 = preset == 3;
    std::string extension = std::filesystem::path(path).extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const bool aac = !mp3 && extension == ".m4a";
    const AudioFileTypeID fileType = mp3 ? kAudioFileMP3Type : (aac ? kAudioFileM4AType : kAudioFileWAVEType);
    const size_t framesCount = std::min(left.size(), right.size());
    AudioStreamBasicDescription output{};
    output.mSampleRate = rate;
    output.mChannelsPerFrame = 2;
    output.mFramesPerPacket = 1;
    if (mp3 || aac) {
        output.mFormatID = mp3 ? kAudioFormatMPEGLayer3 : kAudioFormatMPEG4AAC;
        output.mBytesPerPacket = 0;
    } else {
        output.mFormatID = kAudioFormatLinearPCM;
        output.mBitsPerChannel = preset == 0 ? 16 : (preset == 2 ? 32 : 24);
        output.mBytesPerFrame = 2 * (output.mBitsPerChannel / 8);
        output.mBytesPerPacket = output.mBytesPerFrame;
        output.mFormatFlags = kAudioFormatFlagIsPacked |
            (preset == 2 ? kAudioFormatFlagIsFloat : kAudioFormatFlagIsSignedInteger);
    }
    ExtAudioFileRef file = nullptr;
    OSStatus status = ExtAudioFileCreateWithURL(url, fileType, &output, nullptr,
                                                 kAudioFileFlags_EraseFile, &file);
    CFRelease(url);
    if (status != noErr || !file) return false;

    AudioStreamBasicDescription client{};
    client.mSampleRate = rate;
    client.mFormatID = kAudioFormatLinearPCM;
    client.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    client.mChannelsPerFrame = 2;
    client.mFramesPerPacket = 1;
    client.mBitsPerChannel = 32;
    client.mBytesPerFrame = 2 * sizeof(float);
    client.mBytesPerPacket = client.mBytesPerFrame;
    status = ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat,
                                     sizeof(client), &client);
    if (status == noErr && (mp3 || aac)) {
        AudioConverterRef converter = nullptr;
        UInt32 size = sizeof(converter);
        status = ExtAudioFileGetProperty(file, kExtAudioFileProperty_AudioConverter, &size, &converter);
        if (status == noErr && converter) {
            const UInt32 bitRate = mp3 ? 320000u : 256000u;
            status = AudioConverterSetProperty(converter, kAudioConverterEncodeBitRate,
                                               sizeof(bitRate), &bitRate);
        }
    }

    constexpr UInt32 chunkFrames = 4096;
    std::vector<float> interleaved(static_cast<size_t>(chunkFrames) * 2);
    for (size_t offset = 0; status == noErr && offset < framesCount; offset += chunkFrames) {
        const UInt32 count = static_cast<UInt32>(std::min<size_t>(chunkFrames, framesCount - offset));
        for (UInt32 i = 0; i < count; ++i) {
            interleaved[2 * i] = static_cast<float>(std::clamp(left[offset + i], -1.0, 1.0));
            interleaved[2 * i + 1] = static_cast<float>(std::clamp(right[offset + i], -1.0, 1.0));
        }
        AudioBufferList buffers{};
        buffers.mNumberBuffers = 1;
        buffers.mBuffers[0].mNumberChannels = 2;
        buffers.mBuffers[0].mDataByteSize = count * 2 * sizeof(float);
        buffers.mBuffers[0].mData = interleaved.data();
        status = ExtAudioFileWrite(file, count, &buffers);
    }
    const OSStatus closeStatus = ExtAudioFileDispose(file);
    return status == noErr && closeStatus == noErr;
}
#endif

size_t fadeFramesFor(uint32_t rate, double seconds, size_t limit) {
    const size_t requested = std::max<size_t>(1, static_cast<size_t>(std::llround(rate * seconds)));
    return std::min(requested, limit);
}

template <typename T>
struct ComReleaser {
    void operator()(T* object) const noexcept {
        if (object) object->Release();
    }
};

template <typename T>
using ComPtr = std::unique_ptr<T, ComReleaser<T>>;
} // namespace

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init(uint32_t sr, uint32_t frames) {
    sampleRate.store(sr, std::memory_order_release);
    bufferFrames = frames;

    MasterBus::Config busCfg{};
    busCfg.sampleRate = static_cast<double>(sampleRate.load(std::memory_order_acquire));
    busCfg.bufferFrames = bufferFrames;
    masterBus.init(busCfg);

    loadTestSignal();

    ASIO::ASIOHost::Config outCfg{};
    outCfg.sampleRate = sampleRate.load(std::memory_order_acquire);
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
    outCfg.sampleRate = sampleRate.load(std::memory_order_acquire);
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
    bufferMgr.generateTestTone(trackBuffer, 110.0, 12.0, sampleRate.load(std::memory_order_acquire));
    undoStack.clear();
    playhead.store(0, std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
    selStart.store(0, std::memory_order_release);
    selEnd.store(0, std::memory_order_release);
    splitFrame.store(0, std::memory_order_release);
    loadedFileName = "Internal Mastering Reference (110 Hz Harmonic)";
    loadedFilePath.clear();
}

bool AudioEngine::loadFile(const std::string& path) {
    Core::AudioBuffer loaded;
#ifdef __APPLE__
    if (!loadMacAudioFile(path, loaded)) return false;
#else
    if (!bufferMgr.loadWAV(path, loaded)) return false;
#endif
    uint32_t newSr = loaded.sampleRate;
    if (newSr == 0 || loaded.left.empty() || loaded.right.empty()) return false;
    const std::string newFileName = std::filesystem::u8path(path).filename().u8string();
    audioOut.shutdown();
    {
        std::lock_guard<std::mutex> lock(trackMutex);
        trackBuffer = std::move(loaded);
        sampleRate.store(newSr, std::memory_order_release);
        undoStack.clear();
        playhead.store(0, std::memory_order_release);
        waveRevision.fetch_add(1, std::memory_order_release);
        loadedFileName = newFileName;
        loadedFilePath = path;
        selStart.store(0, std::memory_order_release);
        selEnd.store(0, std::memory_order_release);
        splitFrame.store(0, std::memory_order_release);
    }
    MasterBus::Config busCfg{};
    busCfg.sampleRate = static_cast<double>(newSr);
    busCfg.bufferFrames = bufferFrames;
    masterBus.setSampleRate(busCfg.sampleRate);
    ASIO::ASIOHost::Config outCfg{};
    outCfg.sampleRate = newSr;
    outCfg.bufferFrames = bufferFrames;
    outCfg.channels = 2;
#ifdef __APPLE__
    outCfg.driverIndex = audioOut.getActiveDriverIndex();
#else
    outCfg.driverIndex = -1;
#endif
    if (!audioOut.init(outCfg)) return false;
    audioOut.setCallback([this](double* l, double* r, uint32_t f) { onAudioCallback(l, r, f); });
    return audioOut.start();
}

bool AudioEngine::saveMasterFile(const std::string& path) {
    Core::AudioBuffer rendered;
    {
        std::lock_guard<std::mutex> lock(trackMutex);
        rendered = trackBuffer;
    }
    const size_t validFrames = std::min(rendered.left.size(), rendered.right.size());
    rendered.left.resize(validFrames);
    rendered.right.resize(validFrames);
    if (rendered.frames() == 0) return false;

    DSP::EQ3Band offlineEq = masterBus.getEQ();
    offlineEq.reset();
    constexpr uint32_t blockFrames = 4096;
    for (size_t offset = 0; offset < rendered.frames(); offset += blockFrames) {
        const uint32_t frames = static_cast<uint32_t>(std::min<size_t>(blockFrames, rendered.frames() - offset));
        offlineEq.processStereo(rendered.sampleRate, rendered.left.data() + offset, rendered.right.data() + offset, frames);
    }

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
    return std::min(trackBuffer.left.size(), trackBuffer.right.size());
}

void AudioEngine::copyWaveformPeaks(std::vector<float>& outMin, std::vector<float>& outMax, size_t numBins, double viewStart, double viewEnd) const {
    outMin.assign(numBins, 0.0f);
    outMax.assign(numBins, 0.0f);
    if (numBins == 0) return;

    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    if (total == 0) return;

    double vs = std::clamp(viewStart, 0.0, 0.999);
    double ve = std::clamp(viewEnd, vs + 0.001, 1.0);
    size_t frameStart = std::min(total, static_cast<size_t>(vs * total));
    size_t frameEnd = std::min(total, std::max(frameStart + 1, static_cast<size_t>(ve * total)));
    size_t span = frameEnd - frameStart;

    for (size_t b = 0; b < numBins; ++b) {
        size_t start = frameStart + (b * span) / numBins;
        size_t end = frameStart + ((b + 1) * span) / numBins;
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
    if (!left || !right || frames == 0) return;
    int nMode = noiseMode.load(std::memory_order_acquire);
    bool isPlay = playing.load(std::memory_order_acquire);

    for (uint32_t i = 0; i < frames; ++i) {
        left[i] = 0.0;
        right[i] = 0.0;
    }

    {
        std::unique_lock<std::mutex> trackLock(trackMutex, std::try_to_lock);
        if (isPlay && trackLock.owns_lock()) {
            const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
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
        }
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







size_t AudioEngine::snapToZeroCrossing(size_t frame, size_t totalFrames) const {
    if (totalFrames < 2) return std::min(frame, totalFrames);
    const size_t radius = std::max<size_t>(1, static_cast<size_t>(std::llround(sampleRate.load(std::memory_order_acquire) * 0.002)));
    const size_t center = std::min(frame, totalFrames - 1);
    const size_t first = center > radius ? center - radius : 1;
    const size_t last = center + std::min(radius, totalFrames - 1 - center);
    size_t nearest = center;
    size_t nearestDistance = radius + 1;
    for (size_t i = first; i <= last; ++i) {
        const double before = 0.5 * (trackBuffer.left[i - 1] + trackBuffer.right[i - 1]);
        const double after = 0.5 * (trackBuffer.left[i] + trackBuffer.right[i]);
        if ((before <= 0.0 && after >= 0.0) || (before >= 0.0 && after <= 0.0)) {
            const size_t distance = i > center ? i - center : center - i;
            if (distance < nearestDistance) {
                nearest = i;
                nearestDistance = distance;
            }
        }
    }
    return nearestDistance <= radius ? nearest : center;
}

void AudioEngine::pushUndoSnapshotLocked() {
    if (undoStack.size() == kMaxUndoStates) undoStack.erase(undoStack.begin());
    undoStack.push_back({
        trackBuffer,
        playhead.load(std::memory_order_acquire),
        selStart.load(std::memory_order_acquire),
        selEnd.load(std::memory_order_acquire),
        splitFrame.load(std::memory_order_acquire)
    });
}

void AudioEngine::applyEdgeMicroFades(Core::AudioBuffer& buffer, bool fadeStart, bool fadeEnd) const {
    const size_t frames = std::min(buffer.left.size(), buffer.right.size());
    if (frames < 2) return;
    const size_t rampFrames = fadeFramesFor(sampleRate.load(std::memory_order_acquire), 0.005, frames / 2);
    if (rampFrames < 2) return;
    for (size_t i = 0; i < rampFrames; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(rampFrames - 1);
        const double fadeIn = 0.5 * (1.0 - std::cos(kPi * t));
        if (fadeStart) {
            buffer.left[i] *= fadeIn;
            buffer.right[i] *= fadeIn;
        }
        if (fadeEnd) {
            const size_t index = frames - rampFrames + i;
            const double fadeOut = 0.5 * (1.0 - std::cos(kPi * (1.0 - t)));
            buffer.left[index] *= fadeOut;
            buffer.right[index] *= fadeOut;
        }
    }
}

void AudioEngine::setSelection(size_t startFrame, size_t endFrame) {
    if (startFrame > endFrame) std::swap(startFrame, endFrame);
    const size_t total = getTotalFrames();
    selStart.store(std::min(startFrame, total), std::memory_order_release);
    selEnd.store(std::min(endFrame, total), std::memory_order_release);
}

void AudioEngine::trimToSelection() {
    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    if (total < 32) return;
    const size_t requestedStart = std::min(selStart.load(std::memory_order_acquire), total);
    const size_t requestedEnd = std::min(selEnd.load(std::memory_order_acquire), total);
    if (requestedEnd <= requestedStart + 16) return;
    const size_t s = snapToZeroCrossing(requestedStart, total);
    const size_t e = snapToZeroCrossing(requestedEnd, total);
    if (e <= s + 16) return;

    pushUndoSnapshotLocked();
    Core::AudioBuffer trimmed;
    trimmed.sampleRate = trackBuffer.sampleRate;
    trimmed.channels = trackBuffer.channels;
    trimmed.resize(e - s);
    for (size_t i = s; i < e; ++i) {
        trimmed.left[i - s] = trackBuffer.left[i];
        trimmed.right[i - s] = trackBuffer.right[i];
    }
    applyEdgeMicroFades(trimmed);
    trackBuffer = std::move(trimmed);
    playhead.store(0, std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
    selStart.store(0, std::memory_order_release);
    selEnd.store(0, std::memory_order_release);
    splitFrame.store(0, std::memory_order_release);
}

void AudioEngine::splitAtPlayhead() {
    if (getSelEnd() > getSelStart() + 16) {
        cutSelection();
        return;
    }
    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    if (total < 2) return;
    const size_t pos = snapToZeroCrossing(std::min(playhead.load(std::memory_order_acquire), total - 1), total);
    splitFrame.store(pos, std::memory_order_release);
    selStart.store(0, std::memory_order_release);
    selEnd.store(0, std::memory_order_release);
}

void AudioEngine::cutSelection() {
    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    const size_t requestedStart = std::min(selStart.load(std::memory_order_acquire), total);
    const size_t requestedEnd = std::min(selEnd.load(std::memory_order_acquire), total);
    if (requestedEnd <= requestedStart + 16) return;

    const size_t s = snapToZeroCrossing(requestedStart, total);
    const size_t e = snapToZeroCrossing(requestedEnd, total);
    if (e <= s + 16) return;

    const size_t availableOverlap = std::min(s, total - e);
    const size_t overlap = fadeFramesFor(sampleRate.load(std::memory_order_acquire), 0.010, availableOverlap);
    const size_t joinStart = s - overlap;
    const size_t rightStart = e + overlap;

    pushUndoSnapshotLocked();
    Core::AudioBuffer spliced;
    spliced.sampleRate = trackBuffer.sampleRate;
    spliced.channels = trackBuffer.channels;
    spliced.resize(total - (e - s) - overlap);
    size_t dst = 0;
    for (size_t i = 0; i < joinStart; ++i, ++dst) {
        spliced.left[dst] = trackBuffer.left[i];
        spliced.right[dst] = trackBuffer.right[i];
    }
    for (size_t i = 0; i < overlap; ++i, ++dst) {
        const double t = static_cast<double>(i + 1) / static_cast<double>(overlap + 1);
        const double leftGain = std::cos(0.5 * kPi * t);
        const double rightGain = std::sin(0.5 * kPi * t);
        spliced.left[dst] = trackBuffer.left[joinStart + i] * leftGain + trackBuffer.left[e + i] * rightGain;
        spliced.right[dst] = trackBuffer.right[joinStart + i] * leftGain + trackBuffer.right[e + i] * rightGain;
    }
    for (size_t i = rightStart; i < total; ++i, ++dst) {
        spliced.left[dst] = trackBuffer.left[i];
        spliced.right[dst] = trackBuffer.right[i];
    }
    applyEdgeMicroFades(spliced, s == 0, e == total);

    trackBuffer = std::move(spliced);
    const size_t newJoin = std::min(joinStart + overlap / 2, trackBuffer.left.size());
    playhead.store(newJoin, std::memory_order_release);
    splitFrame.store(newJoin, std::memory_order_release);
    selStart.store(0, std::memory_order_release);
    selEnd.store(0, std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
}

void AudioEngine::applyFadeIn() {
    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    if (total < 16) return;
    size_t s = std::min(selStart.load(std::memory_order_acquire), total);
    size_t e = std::min(selEnd.load(std::memory_order_acquire), total);
    if (e <= s + 16) {
        const size_t ph = std::min(playhead.load(std::memory_order_acquire), total);
        s = 0;
        e = (ph > 32) ? ph : std::min<size_t>(total, sampleRate.load(std::memory_order_acquire));
    }
    size_t len = e - s;
    if (len < 2) return;
    pushUndoSnapshotLocked();
    for (size_t i = 0; i < len; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(len - 1);
        const double gain = 0.5 * (1.0 - std::cos(kPi * t));
        trackBuffer.left[s + i] *= gain;
        trackBuffer.right[s + i] *= gain;
    }
    waveRevision.fetch_add(1, std::memory_order_release);
}

void AudioEngine::applyFadeOut() {
    std::lock_guard<std::mutex> lock(trackMutex);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    if (total < 16) return;
    size_t s = std::min(selStart.load(std::memory_order_acquire), total);
    size_t e = std::min(selEnd.load(std::memory_order_acquire), total);
    if (e <= s + 16) {
        const size_t ph = std::min(playhead.load(std::memory_order_acquire), total);
        if (ph > 0 && ph < total) {
            s = ph;
            e = total;
        } else {
            e = total;
            s = total > sampleRate.load(std::memory_order_acquire) ? total - sampleRate.load(std::memory_order_acquire) : 0;
        }
    }
    size_t len = e - s;
    if (len < 2) return;
    pushUndoSnapshotLocked();
    for (size_t i = 0; i < len; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(len - 1);
        const double gain = 0.5 * (1.0 + std::cos(kPi * t));
        trackBuffer.left[s + i] *= gain;
        trackBuffer.right[s + i] *= gain;
    }
    waveRevision.fetch_add(1, std::memory_order_release);
}

void AudioEngine::undoEdit() {
    std::lock_guard<std::mutex> lock(trackMutex);
    if (undoStack.empty()) return;
    EditSnapshot snapshot = std::move(undoStack.back());
    undoStack.pop_back();
    trackBuffer = std::move(snapshot.buffer);
    const size_t total = std::min(trackBuffer.left.size(), trackBuffer.right.size());
    playhead.store(total == 0 ? 0 : std::min(snapshot.playhead, total - 1), std::memory_order_release);
    waveRevision.fetch_add(1, std::memory_order_release);
    selStart.store(std::min(snapshot.selectionStart, total), std::memory_order_release);
    selEnd.store(std::min(snapshot.selectionEnd, total), std::memory_order_release);
    splitFrame.store(std::min(snapshot.splitFrame, total), std::memory_order_release);
}










bool AudioEngine::saveMasterFormatted(const std::string& path, int formatPreset, std::function<void(float)> onProgress) {
    if (formatPreset < 0 || formatPreset > 3 || path.empty()) return false;
    exportProgress.store(0.02f, std::memory_order_release);
    if (onProgress) onProgress(0.02f);
    Core::AudioBuffer srcCopy;
    uint32_t srcRate = 48000;
    {
        std::lock_guard<std::mutex> lock(trackMutex);
        const size_t validFrames = std::min(trackBuffer.left.size(), trackBuffer.right.size());
        if (validFrames == 0) {
            exportProgress.store(0.0f, std::memory_order_release);
            return false;
        }
        srcCopy = trackBuffer;
        srcCopy.left.resize(validFrames);
        srcCopy.right.resize(validFrames);
        srcRate = trackBuffer.sampleRate;
    }

    uint32_t targetRate = (formatPreset == 0 || formatPreset == 3) ? 44100u : ((formatPreset == 2) ? 96000u : 48000u);
    size_t srcFrames = srcCopy.frames();
    if (srcRate == 0) {
        exportProgress.store(0.0f, std::memory_order_release);
        return false;
    }
    const long double scaledFrames = static_cast<long double>(srcFrames) * targetRate / srcRate;
    const long double maxFrames = std::min(
        static_cast<long double>(std::numeric_limits<size_t>::max()),
        static_cast<long double>(std::numeric_limits<long long>::max()));
    if (scaledFrames > maxFrames) {
        exportProgress.store(0.0f, std::memory_order_release);
        return false;
    }
    size_t dstFrames = static_cast<size_t>(std::llround(scaledFrames));
    if (dstFrames == 0) {
        exportProgress.store(0.0f, std::memory_order_release);
        return false;
    }
    if (formatPreset != 3) {
        const uint32_t bitsPerSample = (formatPreset == 0) ? 16u : ((formatPreset == 2) ? 32u : 24u);
        const uint32_t blockAlign = 2u * (bitsPerSample / 8u);
        if (dstFrames > (std::numeric_limits<uint32_t>::max() - 36u) / blockAlign) {
            exportProgress.store(0.0f, std::memory_order_release);
            return false;
        }
    }

    std::vector<double> resL(dstFrames), resR(dstFrames);
    for (size_t i = 0; i < dstFrames; ++i) {
        double pos = static_cast<double>(i) * static_cast<double>(srcRate) / static_cast<double>(targetRate);
        size_t i0 = std::min(srcFrames - 1, static_cast<size_t>(pos));
        size_t i1 = std::min(srcFrames - 1, i0 + 1);
        double frac = pos - static_cast<double>(i0);
        resL[i] = srcCopy.left[i0] * (1.0 - frac) + srcCopy.left[i1] * frac;
        resR[i] = srcCopy.right[i0] * (1.0 - frac) + srcCopy.right[i1] * frac;
    }

    // Offline render through MasterBus (bypassing monitor calibration)
    MasterBus renderBus;
    renderBus.setSampleRate(static_cast<double>(targetRate));
    renderBus.getEQ().setBypass(masterBus.getEQ().isBypassed());
    renderBus.getEQ().setLowShelf(85.0, masterBus.getEQ().getLowGain());
    renderBus.getEQ().setMidBell(2200.0, masterBus.getEQ().getMidGain(), 1.1);
    renderBus.getEQ().setHighShelf(8500.0, masterBus.getEQ().getHighGain());
    renderBus.setMono(masterBus.isMono());
    renderBus.setDim(masterBus.isDim());
    renderBus.setMr4Cal(false);
    renderBus.getFader().setVolumeDb(masterBus.getFader().getVolumeDb());
    auto& dstRack = renderBus.getRack();
    const auto& srcRack = masterBus.getRack();
    for (int p = 0; p < DSP::kNumRackParams; ++p) dstRack.setParamNormalized(p, srcRack.getParamNormalized(p));
    for (int m = 0; m < 4; ++m) dstRack.setModuleBypass(m, srcRack.isModuleBypassed(m));
    dstRack.setRouteMsAfterEq(srcRack.isRouteMsAfterEq());
    dstRack.setRouteSatBeforeComp(srcRack.isRouteSatBeforeComp());
    dstRack.setRouteMsLimLink(srcRack.isRouteMsLimLink());

    const uint32_t blk = 1024;
    for (size_t off = 0; off < dstFrames; off += blk) {
        uint32_t n = static_cast<uint32_t>(std::min<size_t>(blk, dstFrames - off));
        renderBus.processStereo(resL.data() + off, resR.data() + off, n);
        if ((off & 16383) == 0) { float p = 0.05f + 0.45f * (static_cast<float>(off) / static_cast<float>(dstFrames)); exportProgress.store(p, std::memory_order_release); if (onProgress) onProgress(p); }
    }

#ifdef _WIN32
    // MP3 320 kbps export via Windows Media Foundation
    if (formatPreset == 3) {
        const std::wstring wpath = std::filesystem::u8path(path).wstring();
        if (wpath.empty()) {
            exportProgress.store(0.0f, std::memory_order_release);
            return false;
        }

        const HRESULT startupResult = MFStartup(MF_VERSION);
        bool ok = false;
        if (SUCCEEDED(startupResult)) {
            IMFSinkWriter* rawWriter = nullptr;
            if (SUCCEEDED(MFCreateSinkWriterFromURL(wpath.c_str(), nullptr, nullptr, &rawWriter)) && rawWriter) {
                ComPtr<IMFSinkWriter> writer(rawWriter);
                IMFMediaType* rawOutType = nullptr;
                IMFMediaType* rawInType = nullptr;
                const HRESULT outTypeResult = MFCreateMediaType(&rawOutType);
                ComPtr<IMFMediaType> outType(rawOutType);
                const HRESULT inTypeResult = SUCCEEDED(outTypeResult) ? MFCreateMediaType(&rawInType) : E_FAIL;
                ComPtr<IMFMediaType> inType(rawInType);
                if (SUCCEEDED(outTypeResult) && outType && SUCCEEDED(inTypeResult) && inType) {
                        HRESULT hr = outType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
                        if (SUCCEEDED(hr)) hr = outType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_MP3);
                        if (SUCCEEDED(hr)) hr = outType->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
                        if (SUCCEEDED(hr)) hr = outType->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
                        if (SUCCEEDED(hr)) hr = outType->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 320000 / 8);
                        if (SUCCEEDED(hr)) hr = inType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
                        if (SUCCEEDED(hr)) hr = inType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
                        if (SUCCEEDED(hr)) hr = inType->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
                        if (SUCCEEDED(hr)) hr = inType->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
                        if (SUCCEEDED(hr)) hr = inType->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
                        if (SUCCEEDED(hr)) hr = inType->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
                        if (SUCCEEDED(hr)) hr = inType->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 44100 * 4);

                        DWORD streamIdx = 0;
                        if (SUCCEEDED(hr)) hr = writer->AddStream(outType.get(), &streamIdx);
                        if (SUCCEEDED(hr)) hr = writer->SetInputMediaType(streamIdx, inType.get(), nullptr);
                        if (SUCCEEDED(hr)) hr = writer->BeginWriting();
                        ok = SUCCEEDED(hr);

                        const size_t chunk = 4096;
                        LONGLONG rtPos = 0;
                        for (size_t off = 0; ok && off < dstFrames; off += chunk) {
                            const size_t n = std::min(chunk, dstFrames - off);
                            const DWORD cb = static_cast<DWORD>(n * 4);
                            IMFMediaBuffer* rawBuffer = nullptr;
                            IMFSample* rawSample = nullptr;
                            hr = MFCreateMemoryBuffer(cb, &rawBuffer);
                            ComPtr<IMFMediaBuffer> mediaBuffer(rawBuffer);
                            if (SUCCEEDED(hr) && !mediaBuffer) hr = E_POINTER;
                            if (SUCCEEDED(hr)) hr = MFCreateSample(&rawSample);
                            ComPtr<IMFSample> sample(rawSample);
                            if (SUCCEEDED(hr) && !sample) hr = E_POINTER;
                            BYTE* ptr = nullptr;
                            if (SUCCEEDED(hr)) hr = mediaBuffer->Lock(&ptr, nullptr, nullptr);
                            if (SUCCEEDED(hr)) {
                                if (ptr) {
                                    int16_t* pcm = reinterpret_cast<int16_t*>(ptr);
                                    for (size_t i = 0; i < n; ++i) {
                                        pcm[i * 2] = static_cast<int16_t>(std::llround(std::clamp(resL[off + i], -1.0, 1.0) * 32767.0));
                                        pcm[i * 2 + 1] = static_cast<int16_t>(std::llround(std::clamp(resR[off + i], -1.0, 1.0) * 32767.0));
                                    }
                                } else {
                                    hr = E_POINTER;
                                }
                                const HRESULT unlockResult = mediaBuffer->Unlock();
                                if (SUCCEEDED(hr)) hr = unlockResult;
                            }
                            if (SUCCEEDED(hr)) hr = mediaBuffer->SetCurrentLength(cb);
                            if (SUCCEEDED(hr)) hr = sample->AddBuffer(mediaBuffer.get());
                            const LONGLONG duration = static_cast<LONGLONG>(n) * 10000000LL / 44100LL;
                            if (SUCCEEDED(hr)) hr = sample->SetSampleTime(rtPos);
                            if (SUCCEEDED(hr)) hr = sample->SetSampleDuration(duration);
                            if (SUCCEEDED(hr)) hr = writer->WriteSample(streamIdx, sample.get());
                            if (FAILED(hr)) {
                                ok = false;
                                break;
                            }
                            rtPos += duration;
                            if ((off & 16383) == 0) {
                                const float progress = 0.50f + 0.48f * (static_cast<float>(off) / static_cast<float>(dstFrames));
                                exportProgress.store(progress, std::memory_order_release);
                                if (onProgress) onProgress(progress);
                            }
                        }
                        if (ok) ok = SUCCEEDED(writer->Finalize());
                    }
                }
            }
            MFShutdown();
        exportProgress.store(ok ? 1.0f : 0.0f, std::memory_order_release);
        if (ok && onProgress) onProgress(1.0f);
        exportProgress.store(0.0f, std::memory_order_release);
        return ok;
    }

    // Native WAV Writer: 0 = 16-bit PCM, 1 = 24-bit PCM, 2 = 32-bit IEEE Float
    FILE* fp = nullptr;
    const std::wstring wpath = std::filesystem::u8path(path).wstring();
    if (wpath.empty()) {
        exportProgress.store(0.0f, std::memory_order_release);
        return false;
    }
    _wfopen_s(&fp, wpath.c_str(), L"wb");
    if (!fp) {
        exportProgress.store(0.0f, std::memory_order_release);
        return false;
    }

    uint16_t audioFmt = (formatPreset == 2) ? 3u : 1u;
    uint16_t bitsPerSample = (formatPreset == 0) ? 16u : ((formatPreset == 2) ? 32u : 24u);
    uint16_t blockAlign = 2u * (bitsPerSample / 8u);
    uint32_t byteRate = targetRate * blockAlign;
    uint32_t dataBytes = static_cast<uint32_t>(dstFrames * blockAlign);
    uint32_t riffSize = 36u + dataBytes;

    uint32_t fmtSz = 16;
    uint16_t ch = 2;
    bool writeOk =
        fwrite("RIFF", 1, 4, fp) == 4 &&
        fwrite(&riffSize, 4, 1, fp) == 1 &&
        fwrite("WAVE", 1, 4, fp) == 4 &&
        fwrite("fmt ", 1, 4, fp) == 4 &&
        fwrite(&fmtSz, 4, 1, fp) == 1 &&
        fwrite(&audioFmt, 2, 1, fp) == 1 &&
        fwrite(&ch, 2, 1, fp) == 1 &&
        fwrite(&targetRate, 4, 1, fp) == 1 &&
        fwrite(&byteRate, 4, 1, fp) == 1 &&
        fwrite(&blockAlign, 2, 1, fp) == 1 &&
        fwrite(&bitsPerSample, 2, 1, fp) == 1 &&
        fwrite("data", 1, 4, fp) == 4 &&
        fwrite(&dataBytes, 4, 1, fp) == 1;

    for (size_t i = 0; i < dstFrames; ++i) {
        if (!writeOk) break;
        double l = std::clamp(resL[i], -1.0, 1.0);
        double r = std::clamp(resR[i], -1.0, 1.0);
        if (formatPreset == 0) {
            int16_t sL = static_cast<int16_t>(std::llround(l * 32767.0));
            int16_t sR = static_cast<int16_t>(std::llround(r * 32767.0));
            writeOk = fwrite(&sL, 2, 1, fp) == 1 && fwrite(&sR, 2, 1, fp) == 1;
        } else if (formatPreset == 2) {
            float fL = static_cast<float>(l);
            float fR = static_cast<float>(r);
            writeOk = fwrite(&fL, 4, 1, fp) == 1 && fwrite(&fR, 4, 1, fp) == 1;
        } else {
            int32_t iL = static_cast<int32_t>(std::llround(l * 8388607.0));
            int32_t iR = static_cast<int32_t>(std::llround(r * 8388607.0));
            uint8_t bL[3] = { static_cast<uint8_t>(iL & 0xFF), static_cast<uint8_t>((iL >> 8) & 0xFF), static_cast<uint8_t>((iL >> 16) & 0xFF) };
            uint8_t bR[3] = { static_cast<uint8_t>(iR & 0xFF), static_cast<uint8_t>((iR >> 8) & 0xFF), static_cast<uint8_t>((iR >> 16) & 0xFF) };
            writeOk = fwrite(bL, 1, 3, fp) == 3 && fwrite(bR, 1, 3, fp) == 3;
        }
        if ((i & 32767) == 0) {
            const float progress = 0.50f + 0.48f * (static_cast<float>(i) / static_cast<float>(dstFrames));
            exportProgress.store(progress, std::memory_order_release);
            if (onProgress) onProgress(progress);
        }
    }
    writeOk = fclose(fp) == 0 && writeOk;
    exportProgress.store(writeOk ? 1.0f : 0.0f, std::memory_order_release);
    if (writeOk && onProgress) onProgress(1.0f);
    exportProgress.store(0.0f, std::memory_order_release);
    return writeOk;
#else
    const bool writeOk = writeMacAudioFile(path, formatPreset, targetRate, resL, resR);
    exportProgress.store(writeOk ? 1.0f : 0.0f, std::memory_order_release);
    if (writeOk && onProgress) onProgress(1.0f);
    exportProgress.store(0.0f, std::memory_order_release);
    return writeOk;
#endif
}


static std::string getPresetFilePath(int slot) {
#ifdef __APPLE__
    const char* home = std::getenv("HOME");
    if (!home || !*home) return {};
    const std::filesystem::path dir =
        std::filesystem::path(home) / "Library/Application Support/HitHand Audio/HitHand Master";
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    if (error) return {};
    return (dir / (slot < 0 ? "last_session.cfg" :
                   "preset_" + std::to_string(slot + 1) + ".cfg")).string();
#else
    char* localApp = nullptr;
    size_t len = 0;
    std::string dir = ".";
    if (_dupenv_s(&localApp, &len, "LOCALAPPDATA") == 0 && localApp) {
        dir = std::string(localApp) + "\\Programs\\HitHandMaster";
        free(localApp);
        CreateDirectoryA(dir.c_str(), nullptr);
    }
    if (slot < 0) return dir + "\\last_session.cfg";
    return dir + "\\preset_" + std::to_string(slot + 1) + ".cfg";
#endif
}

bool AudioEngine::savePresetSlot(int slot) {
    std::string path = getPresetFilePath(slot);
    FILE* fp = nullptr;
    fopen_s(&fp, path.c_str(), "w");
    if (!fp) return false;

    const auto& eq = masterBus.getEQ();
    const auto& r = masterBus.getRack();
    fprintf(fp, "EQ %.6f %.6f %.6f %d\n", eq.getLowGain(), eq.getMidGain(), eq.getHighGain(), eq.isBypassed() ? 1 : 0);
    fprintf(fp, "BUS %.6f %d %d %d\n", masterBus.getFader().getVolumeDb(), masterBus.isMono() ? 1 : 0, masterBus.isDim() ? 1 : 0, masterBus.isMr4Cal() ? 1 : 0);
    fprintf(fp, "ROUTE %d %d %d\n", r.isRouteMsAfterEq() ? 1 : 0, r.isRouteSatBeforeComp() ? 1 : 0, r.isRouteMsLimLink() ? 1 : 0);
    fprintf(fp, "BYP %d %d %d %d\n", r.isModuleBypassed(0) ? 1 : 0, r.isModuleBypassed(1) ? 1 : 0, r.isModuleBypassed(2) ? 1 : 0, r.isModuleBypassed(3) ? 1 : 0);
    fprintf(fp, "PARAMS");
    for (int p = 0; p < DSP::kNumRackParams; ++p) {
        fprintf(fp, " %.6f", r.getParamNormalized(p));
    }
    fprintf(fp, "\n");
    fclose(fp);
    if (slot >= 0) activePresetSlot.store(slot, std::memory_order_release);
    return true;
}

bool AudioEngine::loadPresetSlot(int slot) {
    std::string path = getPresetFilePath(slot);
    FILE* fp = nullptr;
    fopen_s(&fp, path.c_str(), "r");
    auto& eq = masterBus.getEQ();
    auto& r = masterBus.getRack();

    if (!fp) {
        if (slot < 0 || slot > 3) return false;
        // Built-in factory presets P1..P4 if user hasn't overwritten the slot yet
        eq.setLowShelf(85.0, 0.0); eq.setMidBell(2200.0, 0.0, 1.1); eq.setHighShelf(8500.0, 0.0); eq.setBypass(false);
        for (int m = 0; m < 4; ++m) r.setModuleBypass(m, false);
        r.setParamNormalized(DSP::kMsWidth, 1.25 / 2.65);
        r.setParamNormalized(DSP::kSideHpfHz, 0.15);
        r.setParamNormalized(DSP::kPhaseDeg, 0.5);
        r.setParamNormalized(DSP::kMsBalanceDb, 0.5);
        r.setParamNormalized(DSP::kEqSubDb, 0.5);
        r.setParamNormalized(DSP::kEqBodyDb, 0.5);
        r.setParamNormalized(DSP::kEqPresDb, 0.5);
        r.setParamNormalized(DSP::kEqAirDb, 0.5);
        r.setParamNormalized(DSP::kNotchLoHz, 0.0);
        r.setParamNormalized(DSP::kNotchHiHz, 0.0);
        r.setParamNormalized(DSP::kCompLow, 0.18);
        r.setParamNormalized(DSP::kCompMid, 0.15);
        r.setParamNormalized(DSP::kCompHigh, 0.15);
        r.setParamNormalized(DSP::kCompMix, 1.0);
        r.setParamNormalized(DSP::kTubeDrive, 0.15);
        r.setParamNormalized(DSP::kTapeSat, 0.15);
        r.setParamNormalized(DSP::kLimThreshDb, 0.92); // -1.0 dB ceiling
        r.setParamNormalized(DSP::kOutTrimDb, 0.5);

        if (slot == 1) { // P2: WARM TAPE
            r.setParamNormalized(DSP::kEqSubDb, 0.56);
            r.setParamNormalized(DSP::kEqAirDb, 0.55);
            r.setParamNormalized(DSP::kTubeDrive, 0.42);
            r.setParamNormalized(DSP::kTapeSat, 0.48);
        } else if (slot == 2) { // P3: CLUB PUNCH
            r.setParamNormalized(DSP::kSideHpfHz, 0.42);
            r.setParamNormalized(DSP::kEqSubDb, 0.58);
            r.setParamNormalized(DSP::kCompLow, 0.45);
            r.setParamNormalized(DSP::kCompMid, 0.35);
            r.setParamNormalized(DSP::kLimThreshDb, 0.85);
        } else if (slot == 3) { // P4: WIDE AIR
            r.setParamNormalized(DSP::kMsWidth, 1.55 / 2.65);
            r.setParamNormalized(DSP::kEqPresDb, 0.54);
            r.setParamNormalized(DSP::kEqAirDb, 0.62);
            r.setParamNormalized(DSP::kCompHigh, 0.32);
        }
        activePresetSlot.store(slot, std::memory_order_release);
        return true;
    }

    double lo = 0, mid = 0, hi = 0, faderDb = 0;
    int eqByp = 0, mono = 0, dim = 0, cal = 0, r0 = 0, r1 = 0, r2 = 0, b0 = 0, b1 = 0, b2 = 0, b3 = 0;
    if (fscanf_s(fp, "EQ %lf %lf %lf %d\n", &lo, &mid, &hi, &eqByp) == 4) {
        eq.setLowShelf(85.0, lo); eq.setMidBell(2200.0, mid, 1.1); eq.setHighShelf(8500.0, hi); eq.setBypass(eqByp != 0);
    }
    if (fscanf_s(fp, "BUS %lf %d %d %d\n", &faderDb, &mono, &dim, &cal) == 4) {
        masterBus.getFader().setVolumeDb(faderDb);
        masterBus.setMono(mono != 0); masterBus.setDim(dim != 0); masterBus.setMr4Cal(cal != 0);
    }
    if (fscanf_s(fp, "ROUTE %d %d %d\n", &r0, &r1, &r2) == 3) {
        r.setRouteMsAfterEq(r0 != 0); r.setRouteSatBeforeComp(r1 != 0); r.setRouteMsLimLink(r2 != 0);
    }
    if (fscanf_s(fp, "BYP %d %d %d %d\n", &b0, &b1, &b2, &b3) == 4) {
        r.setModuleBypass(0, b0 != 0); r.setModuleBypass(1, b1 != 0); r.setModuleBypass(2, b2 != 0); r.setModuleBypass(3, b3 != 0);
    }
    char tag[32] = {};
    if (fscanf_s(fp, "%31s", tag, (unsigned)_countof(tag)) == 1 && std::string(tag) == "PARAMS") {
        for (int p = 0; p < DSP::kNumRackParams; ++p) {
            double v = 0.0;
            if (fscanf_s(fp, "%lf", &v) == 1) r.setParamNormalized(p, v);
        }
    }
    fclose(fp);
    if (slot >= 0) activePresetSlot.store(slot, std::memory_order_release);
    return true;
}
}} // namespace HitHand::Master

