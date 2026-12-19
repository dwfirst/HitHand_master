#include "VST3Host.h"
#include <windows.h>
#include <objbase.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace HitHand { namespace VST3 {

namespace {

using TUID = char[16];
using tresult = int32_t;
constexpr tresult kResultOk = 0;

struct PFactoryInfo {
    char vendor[64];
    char url[256];
    char email[128];
    int32_t flags;
};

struct PClassInfo {
    TUID cid;
    int32_t cardinality;
    char category[32];
    char name[64];
};

struct ViewRect {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
};

struct FUnknown {
    virtual tresult __stdcall queryInterface(const TUID _iid, void** obj) = 0;
    virtual uint32_t __stdcall addRef() = 0;
    virtual uint32_t __stdcall release() = 0;
};

struct IPluginFactory : public FUnknown {
    virtual tresult __stdcall getFactoryInfo(PFactoryInfo* info) = 0;
    virtual int32_t __stdcall countClasses() = 0;
    virtual tresult __stdcall getClassInfo(int32_t index, PClassInfo* info) = 0;
    virtual tresult __stdcall createInstance(const char* cid, const char* _iid, void** obj) = 0;
};

struct IPluginBase : public FUnknown {
    virtual tresult __stdcall initialize(FUnknown* context) = 0;
    virtual tresult __stdcall terminate() = 0;
};

struct IComponent : public IPluginBase {
    virtual tresult __stdcall getControllerClassId(TUID classId) = 0;
    virtual tresult __stdcall setIoMode(int32_t mode) = 0;
    virtual int32_t __stdcall getBusCount(int32_t mediaType, int32_t dir) = 0;
    virtual tresult __stdcall getBusInfo(int32_t mediaType, int32_t dir, int32_t index, void* bus) = 0;
    virtual tresult __stdcall getRoutingInfo(void* inInfo, void* outInfo) = 0;
    virtual tresult __stdcall activateBus(int32_t mediaType, int32_t dir, int32_t index, uint8_t state) = 0;
    virtual tresult __stdcall setActive(uint8_t state) = 0;
    virtual tresult __stdcall setState(void* state) = 0;
    virtual tresult __stdcall getState(void* state) = 0;
};

struct IEditController : public IPluginBase {
    virtual tresult __stdcall setComponentState(void* state) = 0;
    virtual tresult __stdcall setState(void* state) = 0;
    virtual tresult __stdcall getState(void* state) = 0;
    virtual int32_t __stdcall getParameterCount() = 0;
    virtual tresult __stdcall getParameterInfo(int32_t paramIndex, void* info) = 0;
    virtual tresult __stdcall getParamStringByValue(uint32_t id, double valueNormalized, char16_t* string) = 0;
    virtual tresult __stdcall getParamValueByString(uint32_t id, char16_t* string, double* valueNormalized) = 0;
    virtual double __stdcall normalizedParamToPlain(uint32_t id, double valueNormalized) = 0;
    virtual double __stdcall plainParamToNormalized(uint32_t id, double plainValue) = 0;
    virtual double __stdcall getParamNormalized(uint32_t id) = 0;
    virtual tresult __stdcall setParamNormalized(uint32_t id, double value) = 0;
    virtual tresult __stdcall setComponentHandler(FUnknown* handler) = 0;
    virtual FUnknown* __stdcall createView(const char* name) = 0;
};

struct IPlugView : public FUnknown {
    virtual tresult __stdcall isPlatformTypeSupported(const char* type) = 0;
    virtual tresult __stdcall attached(void* parent, const char* type) = 0;
    virtual tresult __stdcall removed() = 0;
    virtual tresult __stdcall onWheel(float distance) = 0;
    virtual tresult __stdcall onKeyDown(char16_t key, int16_t keyCode, int16_t modifiers) = 0;
    virtual tresult __stdcall onKeyUp(char16_t key, int16_t keyCode, int16_t modifiers) = 0;
    virtual tresult __stdcall getSize(ViewRect* size) = 0;
    virtual tresult __stdcall onSize(ViewRect* newSize) = 0;
    virtual tresult __stdcall onFocus(uint8_t state) = 0;
    virtual tresult __stdcall setFrame(FUnknown* frame) = 0;
    virtual tresult __stdcall canResize() = 0;
    virtual tresult __stdcall checkSizeConstraint(ViewRect* rect) = 0;
};

// Steinberg VST3 Little-Endian COM IIDs
constexpr TUID kIComponentIID      = { (char)0x6A,(char)0x4C,(char)0xA6,(char)0xE8,(char)0x5C,(char)0x9B,(char)0x42,(char)0x4A,(char)0xA2,(char)0xBD,(char)0x97,(char)0xE3,(char)0xBA,(char)0x71,(char)0x27,(char)0x73 };
constexpr TUID kIEditControllerIID = { (char)0x67,(char)0xE5,(char)0xD7,(char)0xDC,(char)0x42,(char)0x1D,(char)0x4E,(char)0x4B,(char)0x9E,(char)0x20,(char)0x68,(char)0x7A,(char)0x20,(char)0x98,(char)0xCB,(char)0x58 };
constexpr TUID kIPlugViewIID       = { (char)0xB2,(char)0x39,(char)0xC3,(char)0x5B,(char)0x0B,(char)0xC1,(char)0x3E,(char)0x45,(char)0x9F,(char)0x84,(char)0x75,(char)0x7A,(char)0xE8,(char)0x95,(char)0x3D,(char)0x5E };

class MinimalHostApp : public FUnknown {
public:
    tresult __stdcall queryInterface(const TUID, void** obj) override { if (obj) *obj = nullptr; return -1; }
    uint32_t __stdcall addRef() override { return 1; }
    uint32_t __stdcall release() override { return 1; }
};

class MinimalComponentHandler : public FUnknown {
public:
    tresult __stdcall queryInterface(const TUID, void** obj) override { if (obj) *obj = nullptr; return -1; }
    uint32_t __stdcall addRef() override { return 1; }
    uint32_t __stdcall release() override { return 1; }
    virtual tresult __stdcall beginEdit(uint32_t) { return kResultOk; }
    virtual tresult __stdcall performEdit(uint32_t, double) { return kResultOk; }
    virtual tresult __stdcall endEdit(uint32_t) { return kResultOk; }
    virtual tresult __stdcall restartComponent(int32_t) { return kResultOk; }
};

static MinimalHostApp g_hostApp;
static MinimalComponentHandler g_compHandler;

} // namespace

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
    if (in.is_open()) std::getline(in, customDir);
}

void VST3Host::saveConfig() const {
    std::ofstream out(getConfigPath(), std::ios::trunc);
    if (out.is_open()) out << customDir << "\n";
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
    if (!customDir.empty()) roots.emplace_back(customDir);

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
                if (fs::is_directory(it->path(), ec)) it.disable_recursion_pending();
            }
        }
    }
    std::sort(catalog.begin(), catalog.end(), [](const auto& a, const auto& b) {
        return a.name < b.name;
    });
}

bool VST3Host::loadPlugin(size_t slotIndex, const std::string& bundlePath, void* parentHwnd) {
    if (slotIndex >= kNumSlots) return false;
    unloadPlugin(slotIndex);

    fs::path p(fs::u8path(bundlePath));
    fs::path binaryPath = p;
    std::error_code ec;
    if (fs::is_directory(p, ec)) {
        fs::path x64Bin = p / "Contents" / "x86_64-win" / p.filename();
        if (fs::exists(x64Bin, ec)) binaryPath = x64Bin;
    }

    HMODULE mod = LoadLibraryW(binaryPath.wstring().c_str());
    if (!mod) return false;

    using InitDllFn = bool(__stdcall*)();
    if (auto initFn = reinterpret_cast<InitDllFn>(GetProcAddress(mod, "InitDll"))) initFn();

    using GetFactoryFn = IPluginFactory*(__stdcall*)();
    auto getFactory = reinterpret_cast<GetFactoryFn>(GetProcAddress(mod, "GetPluginFactory"));
    IComponent* comp = nullptr;
    IEditController* ctrl = nullptr;
    IPlugView* view = nullptr;

    if (getFactory) {
        if (IPluginFactory* factory = getFactory()) {
            int32_t count = factory->countClasses();
            for (int32_t i = 0; i < count; ++i) {
                PClassInfo info{};
                if (factory->getClassInfo(i, &info) == kResultOk && std::strcmp(info.category, "Audio Module Class") == 0) {
                    if (factory->createInstance(info.cid, kIComponentIID, reinterpret_cast<void**>(&comp)) == kResultOk && comp) {
                        comp->initialize(&g_hostApp);
                        if (comp->queryInterface(kIEditControllerIID, reinterpret_cast<void**>(&ctrl)) != kResultOk || !ctrl) {
                            TUID ctrlCid{};
                            if (comp->getControllerClassId(ctrlCid) == kResultOk) {
                                if (factory->createInstance(ctrlCid, kIEditControllerIID, reinterpret_cast<void**>(&ctrl)) == kResultOk && ctrl) {
                                    ctrl->initialize(&g_hostApp);
                                }
                            }
                        }
                        if (ctrl) { ctrl->setComponentHandler(&g_compHandler);
                            if (FUnknown* rawView = ctrl->createView("editor")) {
                                rawView->queryInterface(kIPlugViewIID, reinterpret_cast<void**>(&view));
                                rawView->release();
                            }
                        }
                        break;
                    }
                }
            }
            factory->release();
        }
    }

    slots[slotIndex].path = bundlePath;
    slots[slotIndex].name = p.stem().u8string();
    slots[slotIndex].moduleHandle = reinterpret_cast<void*>(mod);
    slots[slotIndex].componentPtr = reinterpret_cast<void*>(comp);
    slots[slotIndex].controllerPtr = reinterpret_cast<void*>(ctrl);
    slots[slotIndex].plugViewPtr = reinterpret_cast<void*>(view);
    slots[slotIndex].loaded = true;
    slots[slotIndex].hasEditor = (view != nullptr);
    slots[slotIndex].bypass = false;

    if (parentHwnd && view) {
        attachSlotEditor(slotIndex, parentHwnd);
    }
    return true;
}

void VST3Host::attachSlotEditor(size_t slotIndex, void* parentHwnd) {
    if (slotIndex >= kNumSlots || !parentHwnd) return;
    auto* view = reinterpret_cast<IPlugView*>(slots[slotIndex].plugViewPtr);
    if (!view) return;
    if (view->isPlatformTypeSupported("HWND") == kResultOk) {
        view->attached(parentHwnd, "HWND");
        RECT rc{};
        GetClientRect(reinterpret_cast<HWND>(parentHwnd), &rc);
        ViewRect vr{ 0, 0, rc.right - rc.left, rc.bottom - rc.top };
        view->onSize(&vr);
    }
}

void VST3Host::detachSlotEditor(size_t slotIndex) {
    if (slotIndex >= kNumSlots) return;
    auto* view = reinterpret_cast<IPlugView*>(slots[slotIndex].plugViewPtr);
    if (view) {
        view->removed();
    }
}

void VST3Host::resizeSlotEditor(size_t slotIndex, int width, int height) {
    if (slotIndex >= kNumSlots) return;
    auto* view = reinterpret_cast<IPlugView*>(slots[slotIndex].plugViewPtr);
    if (view && width > 0 && height > 0) {
        ViewRect vr{ 0, 0, width, height };
        view->onSize(&vr);
    }
}

void VST3Host::unloadPlugin(size_t slotIndex) {
    if (slotIndex >= kNumSlots) return;
    detachSlotEditor(slotIndex);
    if (auto* view = reinterpret_cast<IPlugView*>(slots[slotIndex].plugViewPtr)) view->release();
    if (auto* ctrl = reinterpret_cast<IEditController*>(slots[slotIndex].controllerPtr)) {
        if (ctrl != slots[slotIndex].componentPtr) ctrl->terminate();
        ctrl->release();
    }
    if (auto* comp = reinterpret_cast<IComponent*>(slots[slotIndex].componentPtr)) {
        comp->terminate();
        comp->release();
    }
    if (slots[slotIndex].moduleHandle) {
        HMODULE mod = reinterpret_cast<HMODULE>(slots[slotIndex].moduleHandle);
        using ExitDllFn = bool(__stdcall*)();
        if (auto exitFn = reinterpret_cast<ExitDllFn>(GetProcAddress(mod, "ExitDll"))) exitFn();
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

