#include "ASIOHost.h"
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <objbase.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace HitHand { namespace ASIO {

namespace {

#pragma pack(push, 4)
struct AsioChannelInfo {
    long channel;
    long isInput;
    long isActive;
    long channelGroup;
    long type;
    char name[32];
};

struct AsioBufferInfo {
    long isInput;
    long channelNum;
    void* buffers[2];
};

struct AsioTime {
    long reserved[4];
    double samplePosition;
    double systemTime;
    double sampleRate;
    unsigned long flags;
    char future[12];
};

struct AsioCallbacks {
    void (*bufferSwitch)(long doubleBufferIndex, long directProcess);
    void (*sampleRateDidChange)(double sRate);
    long (*asioMessage)(long selector, long value, void* message, double* opt);
    AsioTime* (*bufferSwitchTimeInfo)(AsioTime* params, long doubleBufferIndex, long directProcess);
};
#pragma pack(pop)

// Native Steinberg IASIO vtable layout (zero external headers required)
struct INativeAsio : public IUnknown {
    virtual long __stdcall init(void* sysHandle) = 0;
    virtual void __stdcall getDriverName(char* name) = 0;
    virtual long __stdcall getDriverVersion() = 0;
    virtual void __stdcall getErrorMessage(char* string) = 0;
    virtual long __stdcall start() = 0;
    virtual long __stdcall stop() = 0;
    virtual long __stdcall getChannels(long* numInputChannels, long* numOutputChannels) = 0;
    virtual long __stdcall getLatencies(long* inputLatency, long* outputLatency) = 0;
    virtual long __stdcall getBufferSize(long* minSize, long* maxSize, long* preferredSize, long* granularity) = 0;
    virtual long __stdcall canSampleRate(double sampleRate) = 0;
    virtual long __stdcall getSampleRate(double* sampleRate) = 0;
    virtual long __stdcall setSampleRate(double sampleRate) = 0;
    virtual long __stdcall getClockSources(void* clocks, long* numSources) = 0;
    virtual long __stdcall setClockSource(long reference) = 0;
    virtual long __stdcall getSamplePosition(void* sPos, void* tStamp) = 0;
    virtual long __stdcall getChannelInfo(AsioChannelInfo* info) = 0;
    virtual long __stdcall createBuffers(AsioBufferInfo* bufferInfos, long numChannels, long bufferSize, AsioCallbacks* callbacks) = 0;
    virtual long __stdcall disposeBuffers() = 0;
    virtual long __stdcall controlPanel() = 0;
    virtual long __stdcall future(long selector, void* opt) = 0;
    virtual long __stdcall outputReady() = 0;
};

struct ActiveAsioContext {
    INativeAsio* drv = nullptr;
    AsioBufferInfo bufInfo[2]{};
    long sampleType = 18; // ASIOSTInt32LSB
    uint32_t bufferSize = 512;
    ASIOHost::AudioCallback* cb = nullptr;
    std::vector<double> left;
    std::vector<double> right;
    uint32_t rng = 0x5A17C391u;
    bool supportsOutputReady = false;
};

static ActiveAsioContext g_asioCtx;

double nextAsioTpdf() {
    auto u = [&]() -> double {
        g_asioCtx.rng ^= g_asioCtx.rng << 13;
        g_asioCtx.rng ^= g_asioCtx.rng >> 17;
        g_asioCtx.rng ^= g_asioCtx.rng << 5;
        return static_cast<double>(g_asioCtx.rng) / static_cast<double>(0xFFFFFFFFu);
    };
    return u() - u();
}

void writeAsioChannel(void* dst, long type, const double* src, uint32_t frames) {
    if (!dst) return;
    if (type == 18) { // ASIOSTInt32LSB (Audient iD4 / standard 24-in-32 ASIO)
        auto* out = static_cast<int32_t*>(dst);
        constexpr double scale = 2147483647.0;
        for (uint32_t i = 0; i < frames; ++i) {
            double s = std::clamp(src[i], -1.0, 1.0) * scale + nextAsioTpdf() * 256.0;
            out[i] = static_cast<int32_t>(std::llround(std::clamp(s, -2147483648.0, 2147483647.0)));
        }
    } else if (type == 17) { // ASIOSTInt24LSB
        auto* out = static_cast<uint8_t*>(dst);
        constexpr double scale = 8388607.0;
        for (uint32_t i = 0; i < frames; ++i) {
            double s = std::clamp(src[i], -1.0, 1.0) * scale + nextAsioTpdf();
            int32_t v = static_cast<int32_t>(std::llround(std::clamp(s, -8388608.0, 8388607.0)));
            out[i * 3 + 0] = static_cast<uint8_t>(v & 0xFF);
            out[i * 3 + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
            out[i * 3 + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        }
    } else if (type == 16) { // ASIOSTInt16LSB
        auto* out = static_cast<int16_t*>(dst);
        constexpr double scale = 32767.0;
        for (uint32_t i = 0; i < frames; ++i) {
            double s = std::clamp(src[i], -1.0, 1.0) * scale + nextAsioTpdf();
            out[i] = static_cast<int16_t>(std::llround(std::clamp(s, -32768.0, 32767.0)));
        }
    } else if (type == 19) { // ASIOSTFloat32LSB
        auto* out = static_cast<float*>(dst);
        for (uint32_t i = 0; i < frames; ++i) {
            out[i] = static_cast<float>(std::clamp(src[i], -1.0, 1.0));
        }
    } else if (type == 20) { // ASIOSTFloat64LSB
        auto* out = static_cast<double*>(dst);
        std::memcpy(out, src, frames * sizeof(double));
    }
}

void asioBufferSwitch(long index, long) {
    const uint32_t frames = g_asioCtx.bufferSize;
    std::fill(g_asioCtx.left.begin(), g_asioCtx.left.end(), 0.0);
    std::fill(g_asioCtx.right.begin(), g_asioCtx.right.end(), 0.0);

    if (g_asioCtx.cb && *g_asioCtx.cb) {
        (*g_asioCtx.cb)(g_asioCtx.left.data(), g_asioCtx.right.data(), frames);
    }

    writeAsioChannel(g_asioCtx.bufInfo[0].buffers[index], g_asioCtx.sampleType, g_asioCtx.left.data(), frames);
    writeAsioChannel(g_asioCtx.bufInfo[1].buffers[index], g_asioCtx.sampleType, g_asioCtx.right.data(), frames);

    if (g_asioCtx.supportsOutputReady && g_asioCtx.drv) {
        g_asioCtx.drv->outputReady();
    }
}

AsioTime* asioBufferSwitchTimeInfo(AsioTime* params, long index, long directProcess) {
    asioBufferSwitch(index, directProcess);
    return params;
}

void asioSampleRateDidChange(double) {}

long asioMessage(long selector, long value, void*, double*) {
    if (selector == 1) return 1; // kAsioSelectorSupported
    if (selector == 2) return 1; // kAsioEngineVersion
    if (selector == 3) return 0; // kAsioResetRequest
    if (selector == 7) return 1; // kAsioSupportsTimeInfo
    (void)value;
    return 0;
}

} // namespace

std::vector<AsioDriverInfo> ASIOHost::enumerateAsioDrivers() {
    std::vector<AsioDriverInfo> list;
    HKEY hAsio = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\ASIO", 0, KEY_READ, &hAsio) != ERROR_SUCCESS) {
        return list;
    }

    char subKeyName[256];
    DWORD idx = 0;
    while (true) {
        DWORD nameLen = sizeof(subKeyName);
        if (RegEnumKeyExA(hAsio, idx++, subKeyName, &nameLen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
            break;
        }
        HKEY hSub = nullptr;
        if (RegOpenKeyExA(hAsio, subKeyName, 0, KEY_READ, &hSub) == ERROR_SUCCESS) {
            char clsidBuf[128] = {};
            DWORD clsidSize = sizeof(clsidBuf);
            char descBuf[256] = {};
            DWORD descSize = sizeof(descBuf);
            if (RegQueryValueExA(hSub, "CLSID", nullptr, nullptr, reinterpret_cast<LPBYTE>(clsidBuf), &clsidSize) == ERROR_SUCCESS) {
                AsioDriverInfo info;
                if (RegQueryValueExA(hSub, "Description", nullptr, nullptr, reinterpret_cast<LPBYTE>(descBuf), &descSize) == ERROR_SUCCESS && descBuf[0]) {
                    info.name = descBuf;
                } else {
                    info.name = subKeyName;
                }
                info.clsid = clsidBuf;
                list.push_back(std::move(info));
            }
            RegCloseKey(hSub);
        }
    }
    RegCloseKey(hAsio);
    return list;
}

ASIOHost::~ASIOHost() {
    shutdown();
}

bool ASIOHost::init(const Config& cfg) {
    shutdown();
    config = cfg;
    auto drivers = enumerateAsioDrivers();
    if (config.driverIndex >= 0 && config.driverIndex < static_cast<int>(drivers.size())) {
        deviceName = "ASIO: " + drivers[config.driverIndex].name;
    } else {
        config.driverIndex = -1;
        WAVEOUTCAPSA caps{};
        if (waveOutGetNumDevs() > 0 && waveOutGetDevCapsA(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            deviceName = std::string("WinDirect: ") + caps.szPname;
        } else {
            deviceName = "Internal Sync Clock";
        }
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
    nativeAsioActive.store(false, std::memory_order_release);
}

void ASIOHost::openControlPanel() { if (g_asioCtx.drv) { g_asioCtx.drv->controlPanel(); } else { openPanelRequest.store(true, std::memory_order_release); } }

void ASIOHost::audioThreadLoop() {
    OleInitialize(nullptr);
    auto drivers = enumerateAsioDrivers();

    if (config.driverIndex >= 0 && config.driverIndex < static_cast<int>(drivers.size())) {
        std::string clsidStr = drivers[config.driverIndex].clsid;
        std::wstring wClsid(clsidStr.begin(), clsidStr.end());
        CLSID clsid{};
        if (SUCCEEDED(CLSIDFromString(wClsid.c_str(), &clsid))) {
            INativeAsio* drv = nullptr;
            if (SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, clsid, reinterpret_cast<void**>(&drv))) && drv) {
                if (drv->init(config.sysHwnd ? config.sysHwnd : GetDesktopWindow()) == 1) {
                    long inCh = 0, outCh = 0;
                    long minSz = 64, maxSz = 4096, prefSz = 512, gran = 0;
                    drv->getChannels(&inCh, &outCh);
                    drv->getBufferSize(&minSz, &maxSz, &prefSz, &gran);
                    if (outCh >= 2) {
                        uint32_t asioFrames = (prefSz > 0) ? static_cast<uint32_t>(prefSz) : config.bufferFrames;
                        config.bufferFrames = asioFrames;
                        if (drv->canSampleRate(static_cast<double>(config.sampleRate)) == 0) {
                            drv->setSampleRate(static_cast<double>(config.sampleRate));
                        } else {
                            double curSr = 48000.0;
                            if (drv->getSampleRate(&curSr) == 0 && curSr > 0.0) {
                                config.sampleRate = static_cast<uint32_t>(curSr);
                            }
                        }

                        AsioChannelInfo chInfo{};
                        chInfo.isInput = 0;
                        chInfo.channel = 0;
                        drv->getChannelInfo(&chInfo);

                        g_asioCtx.drv = drv;
                        g_asioCtx.sampleType = chInfo.type;
                        g_asioCtx.bufferSize = asioFrames;
                        g_asioCtx.cb = &callback;
                        g_asioCtx.left.assign(asioFrames, 0.0);
                        g_asioCtx.right.assign(asioFrames, 0.0);
                        g_asioCtx.supportsOutputReady = (drv->outputReady() == 0);

                        std::memset(g_asioCtx.bufInfo, 0, sizeof(g_asioCtx.bufInfo));
                        g_asioCtx.bufInfo[0].isInput = 0;
                        g_asioCtx.bufInfo[0].channelNum = 0;
                        g_asioCtx.bufInfo[1].isInput = 0;
                        g_asioCtx.bufInfo[1].channelNum = 1;

                        static AsioCallbacks cbs{
                            &asioBufferSwitch,
                            &asioSampleRateDidChange,
                            &asioMessage,
                            &asioBufferSwitchTimeInfo
                        };

                        if (drv->createBuffers(g_asioCtx.bufInfo, 2, static_cast<long>(asioFrames), &cbs) == 0) {
                            if (drv->start() == 0) {
                                nativeAsioActive.store(true, std::memory_order_release);
                                while (running.load(std::memory_order_acquire)) {
                                    if (openPanelRequest.exchange(false, std::memory_order_acq_rel)) {
                                        drv->controlPanel();
                                    }
                                    MSG asioMsg{};
                                    while (PeekMessageW(&asioMsg, nullptr, 0, 0, PM_REMOVE)) {
                                        TranslateMessage(&asioMsg);
                                        DispatchMessageW(&asioMsg);
                                    }
                                    Sleep(10);
                                }
                                drv->stop();
                                drv->disposeBuffers();
                                drv->Release();
                                g_asioCtx.drv = nullptr;
                                nativeAsioActive.store(false, std::memory_order_release);
                                OleUninitialize();
                                return;
                            }
                            drv->disposeBuffers();
                        }
                    }
                }
                drv->Release();
            }
        }
    }

    OleUninitialize();
    fallbackThreadLoop();
}

void ASIOHost::fallbackThreadLoop() {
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
                if (running.load(std::memory_order_acquire)) fillAndSubmit(i);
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



