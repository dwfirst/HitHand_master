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

struct DiscoveredPlugin {
    std::string name;
    std::string path;
};

class VST3Host {
public:
    static constexpr size_t kNumSlots = 3;

    VST3Host() = default;
    ~VST3Host();

    void init();
    void shutdown();

    void rescanPlugins();
    void setCustomSearchDir(const std::string& dir);
    std::string getCustomSearchDir() const { return customDir; }
    const std::vector<DiscoveredPlugin>& getDiscoveredPlugins() const { return catalog; }

    bool loadPlugin(size_t slotIndex, const std::string& bundlePath);
    void unloadPlugin(size_t slotIndex);

    void setBypass(size_t slotIndex, bool bypass);
    bool isBypassed(size_t slotIndex) const;
    void setGlobalBypass(bool bypass) { globalBypass = bypass; }
    bool isGlobalBypassed() const { return globalBypass; }

    const PluginSlot& getSlot(size_t index) const { return slots[index]; }
    void processStereo(double* left, double* right, uint32_t frames);

private:
    void loadConfig();
    void saveConfig() const;
    std::string getConfigPath() const;

    std::array<PluginSlot, kNumSlots> slots{};
    std::vector<DiscoveredPlugin> catalog;
    std::string customDir;
    bool globalBypass = false;
};

}} // namespace HitHand::VST3
