#include "VST3Host.h"
#include <filesystem>

namespace HitHand { namespace VST3 {

VST3Host::VST3Host() = default;

void VST3Host::init() {
    // Инициализация VST3 SDK
}

void VST3Host::shutdown() {
    // Очистка слотов
}

bool VST3Host::addSlot(const SlotConfig& config) {
    slots.push_back(config);
    return true;
}

bool VST3Host::removeSlot(uint32_t index) {
    if (index >= slots.size()) return false;
    slots.erase(slots.begin() + index);
    return true;
}

void VST3Host::setBypass(uint32_t index, bool bypass) {
    if (index < slots.size()) {
        slots[index].bypass = bypass;
    }
}

void VST3Host::setEnabled(uint32_t index, bool enabled) {
    if (index < slots.size()) {
        slots[index].enabled = enabled;
    }
}

}} // namespace HitHand::VST3
