#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace HitHand { namespace VST3 {

struct PluginSlot {
    std::string name = "Empty Slot";
    std::string path;
    bool loaded = false;
    bool bypass = false;
    void* moduleHandle = nullptr;
};

class VST3Host {
public:
    static constexpr size_t kNumSlots = 3;

    VST3Host() = default;
    ~VST3Host();

    void init();
    void shutdown();

    std::vector<std::string> scanStandardPaths() const;
    bool loadPlugin(size_t slotIndex, const std::string& bundlePath);
    void unloadPlugin(size_t slotIndex);

    void setBypass(size_t slotIndex, bool bypass);
    bool isBypassed(size_t slotIndex) const;
    void setGlobalBypass(bool bypass) { globalBypass = bypass; }
    bool isGlobalBypassed() const { return globalBypass; }

    const PluginSlot& getSlot(size_t index) const { return slots[index]; }
    void processStereo(double* left, double* right, uint32_t frames);

private:
    std::array<PluginSlot, kNumSlots> slots{};
    bool globalBypass = false;
};

}} // namespace HitHand::VST3
