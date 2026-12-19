#include "../asio/AsioHost.h"
#include <stdexcept>

namespace hit_hand {

AsioHost::AsioHost(const Config& config) : config_(config) {
    // Инициализация ASIO SDK
    asioInterface.initialize();
    
    // Настройка miniaudio для fallback
    deviceConfig_ = {};
    deviceConfig_.type = ma_device_type_output;
    deviceConfig_.playback.sampleRate = config_.sampleRate;
    deviceConfig_.playback.format = ma_format_float;
    deviceConfig_.playback.channels = 2;
    deviceConfig_.playback.deviceId = ma_device_get_default_output_device_id();
}

AsioHost::~AsioHost() {
    shutdown();
}

bool AsioHost::initialize() {
    if (config_.useAsio) {
        // ASIO инициализация
        asioInterface.initialize();
        
        // Поиск ASIO драйвера устройства
        std::string driverName = "ASIO4ALL"; // Или конкретное устройство
        
        if (!asioInterface.openDriver(driverName.c_str())) {
            return false;
        }
        
        // Настройка буфера
        asioInterface.setBufferSize(config_.bufferFrames);
        asioInterface.setSampleRate(config_.sampleRate);
        
        initialized_ = true;
        return true;
    } else {
        // WASAPI fallback через miniaudio
        deviceConfig_.type = ma_device_type_both;
        deviceConfig_.playback.sampleRate = config_.sampleRate;
        deviceConfig_.capture.sampleRate = config_.sampleRate;
        deviceConfig_.playback.format = ma_format_float;
        deviceConfig_.capture.format = ma_format_float;
        deviceConfig_.playback.channels = 2;
        deviceConfig_.capture.channels = 2;
        
        if (!ma_device_init(&device_, &deviceConfig_)) {
            return false;
        }
        
        initialized_ = true;
        return true;
    }
}

void AsioHost::shutdown() {
    if (initialized_) {
        if (config_.useAsio) {
            asioInterface.closeDriver();
        } else {
            ma_device_uninit(&device_);
        }
        initialized_ = false;
    }
}

bool AsioHost::start() {
    if (!initialized_) return false;
    
    if (config_.useAsio) {
        asioInterface.start();
    } else {
        ma_device_start(&device_);
    }
    
    running_ = true;
    isRunning_ = true;
    return true;
}

void AsioHost::stop() {
    if (config_.useAsio) {
        asioInterface.stop();
    } else {
        ma_device_stop(&device_);
    }
    
    running_ = false;
    isRunning_ = false;
}

bool AsioHost::readBuffer(ma_uint32* pOutputData, ma_uint32 frames) {
    if (!initialized_) return false;
    
    if (config_.useAsio) {
        // ASIO input чтение
        asioInterface.read(pOutputData, frames);
        return true;
    } else {
        // WASAPI capture
        ma_uint32 writtenFrames = 0;
        ma_device_read(&device_, pOutputData, frames, &writtenFrames);
        return writtenFrames > 0;
    }
}

bool AsioHost::writeBuffer(const ma_float* pInputData, ma_uint32 frames) {
    if (!initialized_) return false;
    
    if (config_.useAsio) {
        // ASIO output запись
        asioInterface.write(pInputData, frames);
        return true;
    } else {
        // WASAPI playback
        ma_uint32 writtenFrames = 0;
        ma_device_write(&device_, pInputData, frames, &writtenFrames);
        return writtenFrames > 0;
    }
}

std::string AsioHost::getLastError() const {
    return "ASIO error"; // Упрощенная реализация
}

} // namespace hit_hand