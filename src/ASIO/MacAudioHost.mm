#include "ASIOHost.h"
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <algorithm>
#include <cstring>
#include <vector>

namespace HitHand { namespace ASIO {
namespace {

struct MacAudioState {
    AudioUnit unit = nullptr;
    ASIOHost* owner = nullptr;
    std::vector<double> left;
    std::vector<double> right;
    AudioDeviceID device = kAudioObjectUnknown;
};

std::vector<AudioDeviceID> outputDevices() {
    AudioObjectPropertyAddress address{
        kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &address, 0, nullptr, &size) != noErr)
        return {};
    std::vector<AudioDeviceID> all(size / sizeof(AudioDeviceID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, all.data()) != noErr)
        return {};
    std::vector<AudioDeviceID> result;
    for (AudioDeviceID device : all) {
        AudioObjectPropertyAddress outputAddress{
            kAudioDevicePropertyStreamConfiguration, kAudioDevicePropertyScopeOutput,
            kAudioObjectPropertyElementMain
        };
        UInt32 bytes = 0;
        if (AudioObjectGetPropertyDataSize(device, &outputAddress, 0, nullptr, &bytes) != noErr || bytes == 0)
            continue;
        std::vector<uint8_t> storage(bytes);
        auto* list = reinterpret_cast<AudioBufferList*>(storage.data());
        if (AudioObjectGetPropertyData(device, &outputAddress, 0, nullptr, &bytes, list) != noErr)
            continue;
        UInt32 channels = 0;
        for (UInt32 i = 0; i < list->mNumberBuffers; ++i) channels += list->mBuffers[i].mNumberChannels;
        if (channels >= 2) result.push_back(device);
    }
    return result;
}

std::string getDeviceLabel(AudioDeviceID device) {
    AudioObjectPropertyAddress address{
        kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    CFStringRef name = nullptr;
    UInt32 size = sizeof(name);
    if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &name) != noErr || !name)
        return "CoreAudio Output";
    char buffer[256]{};
    const bool converted = CFStringGetCString(name, buffer, sizeof(buffer), kCFStringEncodingUTF8);
    CFRelease(name);
    return converted ? std::string(buffer) : "CoreAudio Output";
}

OSStatus renderAudio(void* refCon, AudioUnitRenderActionFlags*, const AudioTimeStamp*,
                     UInt32, UInt32 frames, AudioBufferList* output) {
    auto* state = static_cast<MacAudioState*>(refCon);
    if (!state || !state->owner || !output || output->mNumberBuffers == 0) return noErr;
    if (state->left.size() < frames) {
        for (UInt32 i = 0; i < output->mNumberBuffers; ++i) {
            if (output->mBuffers[i].mData)
                std::memset(output->mBuffers[i].mData, 0, output->mBuffers[i].mDataByteSize);
        }
        return noErr;
    }
    std::fill_n(state->left.data(), frames, 0.0);
    std::fill_n(state->right.data(), frames, 0.0);
    state->owner->processCallback(state->left.data(), state->right.data(), frames);

    if (output->mNumberBuffers == 1) {
        auto* samples = static_cast<float*>(output->mBuffers[0].mData);
        if (!samples) return noErr;
        for (UInt32 i = 0; i < frames; ++i) {
            samples[2 * i] = static_cast<float>(std::clamp(state->left[i], -1.0, 1.0));
            samples[2 * i + 1] = static_cast<float>(std::clamp(state->right[i], -1.0, 1.0));
        }
        output->mBuffers[0].mDataByteSize = frames * 2 * sizeof(float);
    } else {
        for (UInt32 i = 0; i < std::min<UInt32>(2, output->mNumberBuffers); ++i) {
            auto* samples = static_cast<float*>(output->mBuffers[i].mData);
            if (!samples) continue;
            const auto& channel = i == 0 ? state->left : state->right;
            for (UInt32 frame = 0; frame < frames; ++frame)
                samples[frame] = static_cast<float>(std::clamp(channel[frame], -1.0, 1.0));
            output->mBuffers[i].mDataByteSize = frames * sizeof(float);
        }
    }
    return noErr;
}
}

std::vector<AsioDriverInfo> ASIOHost::enumerateAsioDrivers() {
    std::vector<AsioDriverInfo> devices;
    for (AudioDeviceID device : outputDevices())
        devices.push_back({getDeviceLabel(device), std::to_string(device)});
    return devices;
}

ASIOHost::~ASIOHost() { shutdown(); }

bool ASIOHost::init(const Config& cfg) {
    shutdown();
    config = cfg;
    const auto devices = outputDevices();
    if (devices.empty()) return false;
    AudioDeviceID selected = kAudioObjectUnknown;
    if (config.driverIndex >= 0 && config.driverIndex < static_cast<int>(devices.size())) {
        selected = devices[config.driverIndex];
    } else {
        AudioObjectPropertyAddress defaultAddress{
            kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal,
            kAudioObjectPropertyElementMain
        };
        UInt32 size = sizeof(selected);
        if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &defaultAddress, 0, nullptr,
                                       &size, &selected) != noErr ||
            std::find(devices.begin(), devices.end(), selected) == devices.end())
            selected = devices.front();
        config.driverIndex = static_cast<int>(std::distance(devices.begin(),
            std::find(devices.begin(), devices.end(), selected)));
    }
    auto* state = new MacAudioState;
    state->owner = this;
    state->device = selected;
    nativeState = state;
    deviceName = getDeviceLabel(state->device);
    AudioComponentDescription description{};
    description.componentType = kAudioUnitType_Output;
    description.componentSubType = kAudioUnitSubType_HALOutput;
    description.componentManufacturer = kAudioUnitManufacturer_Apple;
    AudioComponent component = AudioComponentFindNext(nullptr, &description);
    if (!component || AudioComponentInstanceNew(component, &state->unit) != noErr) {
        shutdown();
        return false;
    }
    UInt32 enabled = 1;
    if (AudioUnitSetProperty(state->unit, kAudioOutputUnitProperty_EnableIO,
                             kAudioUnitScope_Output, 0, &enabled, sizeof(enabled)) != noErr) {
        shutdown();
        return false;
    }
    AURenderCallbackStruct callbackInfo{renderAudio, state};
    if (AudioUnitSetProperty(state->unit, kAudioUnitProperty_SetRenderCallback,
                             kAudioUnitScope_Input, 0, &callbackInfo, sizeof(callbackInfo)) != noErr) {
        shutdown();
        return false;
    }
    AudioStreamBasicDescription format{};
    format.mSampleRate = config.sampleRate;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    format.mChannelsPerFrame = 2;
    format.mFramesPerPacket = 1;
    format.mBitsPerChannel = 32;
    format.mBytesPerFrame = 2 * sizeof(float);
    format.mBytesPerPacket = format.mBytesPerFrame;
    const UInt32 maxFrames = std::max<uint32_t>(config.bufferFrames, 2048);
    if (AudioUnitSetProperty(state->unit, kAudioUnitProperty_MaximumFramesPerSlice,
                             kAudioUnitScope_Global, 0, &maxFrames, sizeof(maxFrames)) != noErr ||
        AudioUnitSetProperty(state->unit, kAudioUnitProperty_StreamFormat,
                             kAudioUnitScope_Input, 0, &format, sizeof(format)) != noErr ||
        AudioUnitSetProperty(state->unit, kAudioOutputUnitProperty_CurrentDevice,
                             kAudioUnitScope_Global, 0, &state->device, sizeof(state->device)) != noErr ||
        AudioUnitInitialize(state->unit) != noErr) {
        shutdown();
        return false;
    }
    state->left.resize(maxFrames);
    state->right.resize(state->left.size());
    initialized.store(true, std::memory_order_release);
    return true;
}

void ASIOHost::shutdown() {
    stop();
    auto* state = static_cast<MacAudioState*>(nativeState);
    if (state) {
        if (state->unit) {
            AudioUnitUninitialize(state->unit);
            AudioComponentInstanceDispose(state->unit);
        }
        delete state;
        nativeState = nullptr;
    }
    initialized.store(false, std::memory_order_release);
}

bool ASIOHost::start() {
    auto* state = static_cast<MacAudioState*>(nativeState);
    if (!initialized.load(std::memory_order_acquire) || !state || !state->unit) return false;
    if (running.load(std::memory_order_acquire)) return true;
    if (AudioOutputUnitStart(state->unit) != noErr) return false;
    running.store(true, std::memory_order_release);
    return true;
}

void ASIOHost::stop() {
    if (!running.exchange(false, std::memory_order_acq_rel)) return;
    auto* state = static_cast<MacAudioState*>(nativeState);
    if (state && state->unit) AudioOutputUnitStop(state->unit);
}

void ASIOHost::openControlPanel() {}

}} // namespace HitHand::ASIO
