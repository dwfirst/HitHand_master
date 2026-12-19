#include "ASIOHost.h"
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <algorithm>
#include <chrono>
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
    if (waveOutGetNumDevs() > 0 && waveOutGetDevCapsA(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
        deviceName = caps.szPname;
    } else {
        deviceName = "Internal Sync Clock";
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
    timeBeginPeriod(1);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    const uint32_t frames = config.bufferFrames;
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

    HANDLE hEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HWAVEOUT hWaveOut = nullptr;
    bool use24Bit = true;

    WAVEFORMATEXTENSIBLE wfx24{};
    wfx24.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wfx24.Format.nChannels = 2;
    wfx24.Format.nSamplesPerSec = config.sampleRate;
    wfx24.Format.wBitsPerSample = 24;
    wfx24.Format.nBlockAlign = 6;
    wfx24.Format.nAvgBytesPerSec = config.sampleRate * 6;
    wfx24.Format.cbSize = 22;
    wfx24.Samples.wValidBitsPerSample = 24;
    wfx24.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    wfx24.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;

    if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx24.Format, reinterpret_cast<DWORD_PTR>(hEvent), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        use24Bit = false;
        WAVEFORMATEX wfx16{};
        wfx16.wFormatTag = WAVE_FORMAT_PCM;
        wfx16.nChannels = 2;
        wfx16.nSamplesPerSec = config.sampleRate;
        wfx16.wBitsPerSample = 16;
        wfx16.nBlockAlign = 4;
        wfx16.nAvgBytesPerSec = config.sampleRate * 4;
        waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx16, reinterpret_cast<DWORD_PTR>(hEvent), 0, CALLBACK_EVENT);
    }

    if (!hWaveOut) {
        if (hEvent) CloseHandle(hEvent);
        auto sleepMs = std::max<uint32_t>(1, (frames * 1000) / std::max<uint32_t>(1, config.sampleRate));
        while (running.load(std::memory_order_acquire)) {
            std::fill(left.begin(), left.end(), 0.0);
            std::fill(right.begin(), right.end(), 0.0);
            if (callback) callback(left.data(), right.data(), frames);
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        }
        timeEndPeriod(1);
        return;
    }

    constexpr int kNumBuffers = 4;
    const size_t bytesPerFrame = use24Bit ? 6 : 4;
    const size_t bytesPerBuffer = frames * bytesPerFrame;
    std::vector<std::vector<uint8_t>> rawBuffers(kNumBuffers, std::vector<uint8_t>(bytesPerBuffer, 0));
    std::vector<WAVEHDR> headers(kNumBuffers);

    auto fillAndSubmit = [&](int idx) {
        std::fill(left.begin(), left.end(), 0.0);
        std::fill(right.begin(), right.end(), 0.0);
        if (callback) callback(left.data(), right.data(), frames);

        uint8_t* dst = rawBuffers[idx].data();
        if (use24Bit) {
            constexpr double scale24 = 8388607.0;
            for (uint32_t i = 0; i < frames; ++i) {
                double sL = std::clamp(left[i], -1.0, 1.0) * scale24 + nextTpdf();
                double sR = std::clamp(right[i], -1.0, 1.0) * scale24 + nextTpdf();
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
        } else {
            constexpr double scale16 = 32767.0;
            for (uint32_t i = 0; i < frames; ++i) {
                double sL = std::clamp(left[i], -1.0, 1.0) * scale16 + nextTpdf();
                double sR = std::clamp(right[i], -1.0, 1.0) * scale16 + nextTpdf();
                int16_t vL = static_cast<int16_t>(std::llround(std::clamp(sL, -32768.0, 32767.0)));
                int16_t vR = static_cast<int16_t>(std::llround(std::clamp(sR, -32768.0, 32767.0)));
                std::memcpy(dst + i * 4 + 0, &vL, 2);
                std::memcpy(dst + i * 4 + 2, &vR, 2);
            }
        }

        std::memset(&headers[idx], 0, sizeof(WAVEHDR));
        headers[idx].lpData = reinterpret_cast<LPSTR>(dst);
        headers[idx].dwBufferLength = static_cast<DWORD>(bytesPerBuffer);
        waveOutPrepareHeader(hWaveOut, &headers[idx], sizeof(WAVEHDR));
        waveOutWrite(hWaveOut, &headers[idx], sizeof(WAVEHDR));
    };

    for (int i = 0; i < kNumBuffers; ++i) fillAndSubmit(i);

    while (running.load(std::memory_order_acquire)) {
        WaitForSingleObject(hEvent, 20);
        for (int i = 0; i < kNumBuffers; ++i) {
            if (headers[i].dwFlags & WHDR_DONE) {
                waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
                if (running.load(std::memory_order_acquire)) {
                    fillAndSubmit(i);
                }
            }
        }
    }

    waveOutReset(hWaveOut);
    for (int i = 0; i < kNumBuffers; ++i) {
        if (headers[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
    }
    waveOutClose(hWaveOut);
    if (hEvent) CloseHandle(hEvent);
    timeEndPeriod(1);
}

}} // namespace HitHand::ASIO
