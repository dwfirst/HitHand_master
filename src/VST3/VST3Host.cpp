#include "VST3Host.h"
#include <windows.h>
#include <filesystem>

namespace fs = std::filesystem;

namespace HitHand { namespace VST3 {

VST3Host::~VST3Host() {
    shutdown();
}

void VST3Host::init() {
    auto found = scanStandardPaths();
    for (size_t i = 0; i < kNumSlots && i < found.size(); ++i) {
        loadPlugin(i, found[i]);
    }
}

void VST3Host::shutdown() {
    for (size_t i = 0; i < kNumSlots; ++i) {
        unloadPlugin(i);
    }
}

std::vector<std::string> VST3Host::scanStandardPaths() const {
    std::vector<std::string> results;
    fs::path vstDir = "C:\\Program Files\\Common Files\\VST3";
    std::error_code ec;
    if (!fs::exists(vstDir, ec)) return results;

    for (const auto& entry : fs::recursive_directory_iterator(vstDir, fs::directory_options::skip_permission_denied, ec)) {
        if (entry.path().extension() == ".vst3") {
            results.push_back(entry.path().string());
            if (results.size() >= 16) break;
        }
    }
    return results;
}

bool VST3Host::loadPlugin(size_t slotIndex, const std::string& bundlePath) {
    if (slotIndex >= kNumSlots) return false;
    unloadPlugin(slotIndex);

    fs::path p(bundlePath);
    fs::path binaryPath = p;
    std::error_code ec;
    if (fs::is_directory(p, ec)) {
        fs::path x64Bin = p / "Contents" / "x86_64-win" / p.filename();
        if (fs::exists(x64Bin, ec)) binaryPath = x64Bin;
    }

    HMODULE mod = LoadLibraryW(binaryPath.wstring().c_str());
    slots[slotIndex].path = bundlePath;
    slots[slotIndex].name = p.stem().string();
    slots[slotIndex].moduleHandle = reinterpret_cast<void*>(mod);
    slots[slotIndex].loaded = (mod != nullptr);
    slots[slotIndex].bypass = false;

    if (mod) {
        using InitDllFn = bool(__stdcall*)();
        auto initFn = reinterpret_cast<InitDllFn>(GetProcAddress(mod, "InitDll"));
        if (initFn) initFn();
    }
    return slots[slotIndex].loaded;
}

void VST3Host::unloadPlugin(size_t slotIndex) {
    if (slotIndex >= kNumSlots) return;
    if (slots[slotIndex].moduleHandle) {
        HMODULE mod = reinterpret_cast<HMODULE>(slots[slotIndex].moduleHandle);
        using ExitDllFn = bool(__stdcall*)();
        auto exitFn = reinterpret_cast<ExitDllFn>(GetProcAddress(mod, "ExitDll"));
        if (exitFn) exitFn();
        FreeLibrary(mod);
    }
    slots[slotIndex] = PluginSlot{};
}

void VST3Host::setBypass(size_t slotIndex, bool bypass) {
    if (slotIndex < kNumSlots) slots[slotIndex].bypass = bypass;
}

bool VST3Host::isBypassed(size_t slotIndex) const {
    if (slotIndex >= kNumSlots) return true;
    return globalBypass || slots[slotIndex].bypass;
}

void VST3Host::processStereo(double* left, double* right, uint32_t frames) {
    (void)left;
    (void)right;
    (void)frames;
}

}} // namespace HitHand::VST3
