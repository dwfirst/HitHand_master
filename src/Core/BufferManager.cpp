#include "../core/BufferManager.h"

namespace hit_hand {

BufferManager::BufferManager(const Config& config) : config_(config) {
    // Инициализация буферов
    writeBuffer_.resize(config_.bufferFrames * 2); // stereo
    readBuffer_.resize(config_.bufferFrames * 2);
}

std::vector<float>& BufferManager::getWriteBuffer() {
    return writeBuffer_;
}

const std::vector<float>& BufferManager::getReadBuffer() const {
    return readBuffer_;
}

} // namespace hit_hand