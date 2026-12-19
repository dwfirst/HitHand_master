#include "VST3Host.h"
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace HitHand { namespace VST3 {

VST3Host::~VST3Host() {
    shutdown();
}

void VST3Host::init() {
    loadConfig();
    rescanPlugins();
}

void VST3Host::shutdown() {
    for (size_t i = 0; i < kNumSlots; ++i) {
        unloadPlugin(i);
    }
}

std::string VST3Host::getConfigPath() const {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    return (fs::path(exePath).parent_path() / "HitHand_vst.cfg").string();
}

void VST3Host::loadConfig() {
    std::ifstream in(getConfigPath());
    if (in.is_open()) {
        std::getline(in, customDir);
    }
}

void VST3Host::saveConfig() const {
    std::ofstream out(getConfigPath(), std::ios::trunc);
    if (out.is_open()) {
        out << customDir << "\n";
    }
}

void VST3Host::setCustomSearchDir(const std::string& dir) {
    customDir = dir;
    saveConfig();
    rescanPlugins();
}

void VST3Host::rescanPlugins() {
    catalog.clear();
    std::vector<fs::path> roots = {
        "C:\\Program Files\\Common Files\\VST3",
        "C:\\Program Files (x86)\\Common Files\\VST3"
    };
    if (!customDir.empty()) {
        roots.emplace_back(customDir);
    }

    std::error_code ec;
    for (const auto& root : roots) {
        if (!fs::exists(root, ec)) continue;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) { ec.clear(); continue; }
            if (it->path().extension() == ".vst3") {
                DiscoveredPlugin dp;
                dp.name = it->path().stem().string();
                dp.path = it->path().string();
                catalog.push_back(std::move(dp));
                if (fs::is_directory(it->path(), ec)) {
                    it.disable_recursion_pending();
                }
            }
        }
    }
    std::sort(catalog.begin(), catalog.end(), [](const auto& a, const auto& b) {
        return a.name < b.name;
    });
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
