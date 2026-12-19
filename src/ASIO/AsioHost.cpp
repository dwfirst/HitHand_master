#include "ASIOHost.h"
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace HitHand { namespace ASIO {

ASIOHost::~ASIOHost() {
    shutdown();
}

bool ASIOHost::init(const Config& cfg) {
    shutdown();
    config = cfg;
    WAVEOUTCAPSA caps{};
    if (waveOutGetDevCapsA(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
        deviceName = caps.szPname;
    }
    initialized.store(true, std::memory_order_release);
    return true;
}

void ASIOHost::shutdown() {
    stop();
    initialized.store(false, std::memory_order_release);
}

bool ASIOHost::start() {
    if (!initialized.load(std::memory_order_acquire)) return false;
    if (running.load(std::memory_order_acquire)) return true;
    running.store(true, std::memory_order_release);
    workerThread = std::thread(&ASIOHost::audioThreadLoop, this);
    return true;
}

void ASIOHost::stop() {
    if (!running.exchange(false, std::memory_order_acq_rel)) return;
    if (workerThread.joinable()) {
        workerThread.join();
    }
}

void ASIOHost::audioThreadLoop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    WAVEFORMATEXTENSIBLE wfx{};
    wfx.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wfx.Format.nChannels = 2;
    wfx.Format.nSamplesPerSec = config.sampleRate;
    wfx.Format.wBitsPerSample = 24;
    wfx.Format.nBlockAlign = 6;
    wfx.Format.nAvgBytesPerSec = config.sampleRate * 6;
    wfx.Format.cbSize = 22;
    wfx.Samples.wValidBitsPerSample = 24;
    wfx.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    wfx.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;

    HWAVEOUT hWaveOut = nullptr;
    if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx.Format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        running.store(false, std::memory_order_release);
        return;
    }

    constexpr int kNumBuffers = 3;
    const uint32_t frames = config.bufferFrames;
    const size_t bytesPerBuffer = frames * 6;

    std::vector<std::vector<uint8_t>> rawBuffers(kNumBuffers, std::vector<uint8_t>(bytesPerBuffer, 0));
    std::vector<WAVEHDR> headers(kNumBuffers);
    std::vector<double> left(frames, 0.0);
    std::vector<double> right(frames, 0.0);

    auto nextTpdf = [&]() -> double {
        auto u = [&]() -> double {
            rngState ^= rngState << 13;
            rngState ^= rngState >> 17;
            rngState ^= rngState << 5;
            return static_cast<double>(rngState) / static_cast<double>(0xFFFFFFFFu);
        };
        return u() - u();
    };

    auto fillAndSubmit = [&](int idx) {
        std::fill(left.begin(), left.end(), 0.0);
        std::fill(right.begin(), right.end(), 0.0);
        if (callback) {
            callback(left.data(), right.data(), frames);
        }
        uint8_t* dst = rawBuffers[idx].data();
        constexpr double scale = 8388607.0;
        for (uint32_t i = 0; i < frames; ++i) {
            double sL = std::clamp(left[i], -1.0, 1.0) * scale + nextTpdf();
            double sR = std::clamp(right[i], -1.0, 1.0) * scale + nextTpdf();
            int32_t vL = static_cast<int32_t>(std::llround(std::clamp(sL, -8388608.0, 8388607.0)));
            int32_t vR = static_cast<int32_t>(std::llround(std::clamp(sR, -8388608.0, 8388607.0)));
            size_t o = i * 6;
            dst[o + 0] = static_cast<uint8_t>(vL & 0xFF);
            dst[o + 1] = static_cast<uint8_t>((vL >> 8) & 0xFF);
            dst[o + 2] = static_cast<uint8_t>((vL >> 16) & 0xFF);
            dst[o + 3] = static_cast<uint8_t>(vR & 0xFF);
            dst[o + 4] = static_cast<uint8_t>((vR >> 8) & 0xFF);
            dst[o + 5] = static_cast<uint8_t>((vR >> 16) & 0xFF);
        }
        std::memset(&headers[idx], 0, sizeof(WAVEHDR));
        headers[idx].lpData = reinterpret_cast<LPSTR>(dst);
        headers[idx].dwBufferLength = static_cast<DWORD>(bytesPerBuffer);
        waveOutPrepareHeader(hWaveOut, &headers[idx], sizeof(WAVEHDR));
        waveOutWrite(hWaveOut, &headers[idx], sizeof(WAVEHDR));
    };

    for (int i = 0; i < kNumBuffers; ++i) {
        fillAndSubmit(i);
    }

    int cur = 0;
    while (running.load(std::memory_order_acquire)) {
        if (headers[cur].dwFlags & WHDR_DONE) {
            waveOutUnprepareHeader(hWaveOut, &headers[cur], sizeof(WAVEHDR));
            fillAndSubmit(cur);
            cur = (cur + 1) % kNumBuffers;
        } else {
            Sleep(1);
        }
    }

    waveOutReset(hWaveOut);
    for (int i = 0; i < kNumBuffers; ++i) {
        if (headers[i].dwFlags & WHDR_PREPARED) {
            waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        }
    }
    waveOutClose(hWaveOut);
}

}} // namespace HitHand::ASIO
