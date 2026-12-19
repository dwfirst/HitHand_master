#include "VST3Host.h"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

namespace HitHand { namespace VST3 {

namespace {

using TUID = char[16];
using tresult = int32_t;
constexpr tresult kResultOk = 0;
constexpr tresult kNoInterface = static_cast<tresult>(0x80004002);

#pragma pack(push, 8)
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

struct ProcessSetup {
    int32_t processMode;
    int32_t symbolicSampleSize;
    int32_t maxSamplesPerBlock;
    double sampleRate;
};

struct AudioBusBuffers {
    int32_t numChannels;
    uint64_t silenceFlags;
    union {
        float** channelBuffers32;
        double** channelBuffers64;
    };
};

struct ProcessData {
    int32_t processMode;
    int32_t symbolicSampleSize;
    int32_t numSamples;
    int32_t numInputs;
    int32_t numOutputs;
    AudioBusBuffers* inputs;
    AudioBusBuffers* outputs;
    void* inputParameterChanges;
    void* outputParameterChanges;
    void* inputEvents;
    void* outputEvents;
    void* processContext;
};
#pragma pack(pop)

struct FUnknown {
    virtual tresult __stdcall queryInterface(const TUID _iid, void** obj) = 0;
    virtual uint32_t __stdcall addRef() = 0;
    virtual uint32_t __stdcall release() = 0;
};

struct IBStream : public FUnknown {
    virtual tresult __stdcall read(void* buffer, int32_t numBytes, int32_t* numBytesRead) = 0;
    virtual tresult __stdcall write(void* buffer, int32_t numBytes, int32_t* numBytesWritten) = 0;
    virtual tresult __stdcall seek(int64_t offset, int32_t mode, int64_t* result) = 0;
    virtual tresult __stdcall tell(int64_t* result) = 0;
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
    virtual tresult __stdcall setState(IBStream* state) = 0;
    virtual tresult __stdcall getState(IBStream* state) = 0;
};

struct IAudioProcessor : public FUnknown {
    virtual tresult __stdcall setBusArrangements(uint64_t* inputs, int32_t numIns, uint64_t* outputs, int32_t numOuts) = 0;
    virtual tresult __stdcall getBusArrangement(int32_t dir, int32_t index, uint64_t& arr) = 0;
    virtual tresult __stdcall canProcessSampleSize(int32_t symbolicSampleSize) = 0;
    virtual uint32_t __stdcall getLatencySamples() = 0;
    virtual tresult __stdcall setupProcessing(ProcessSetup& setup) = 0;
    virtual tresult __stdcall setProcessing(uint8_t state) = 0;
    virtual tresult __stdcall process(ProcessData& data) = 0;
    virtual uint32_t __stdcall getTailSamples() = 0;
};

struct IEditController : public IPluginBase {
    virtual tresult __stdcall setComponentState(IBStream* state) = 0;
    virtual tresult __stdcall setState(IBStream* state) = 0;
    virtual tresult __stdcall getState(IBStream* state) = 0;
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

struct IPlugFrame : public FUnknown {
    virtual tresult __stdcall resizeView(void* view, ViewRect* newSize) = 0;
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
    virtual tresult __stdcall setFrame(IPlugFrame* frame) = 0;
    virtual tresult __stdcall canResize() = 0;
    virtual tresult __stdcall checkSizeConstraint(ViewRect* rect) = 0;
};

// Exact Steinberg VST3 COM Little-Endian IIDs (Windows x64 ABI)
constexpr TUID kFUnknownIID         = { (char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0xC0,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x00,(char)0x46 };
constexpr TUID kIBStreamIID         = { (char)0xB0,(char)0x17,(char)0x3B,(char)0xC3,(char)0x7D,(char)0x9D,(char)0x5C,(char)0x49,(char)0xA4,(char)0x6E,(char)0x67,(char)0x5E,(char)0x25,(char)0xB5,(char)0xFA,(char)0x9E };
constexpr TUID kIHostApplicationIID = { (char)0xE8,(char)0x5F,(char)0xE6,(char)0x58,(char)0xC6,(char)0x52,(char)0xC0,(char)0x4E,(char)0x96,(char)0x73,(char)0x47,(char)0x3E,(char)0x10,(char)0xED,(char)0x5F,(char)0x8E };
constexpr TUID kIComponentIID       = { (char)0xE8,(char)0xA6,(char)0x4C,(char)0x6A,(char)0x9B,(char)0x5C,(char)0x4A,(char)0x42,(char)0xA2,(char)0xBD,(char)0x97,(char)0xE3,(char)0xBA,(char)0x71,(char)0x27,(char)0x73 };
constexpr TUID kIAudioProcessorIID  = { (char)0xB7,(char)0x79,(char)0x04,(char)0x42,(char)0x3B,(char)0x19,(char)0xCE,(char)0x42,(char)0xAC,(char)0x16,(char)0x3D,(char)0x17,(char)0xDD,(char)0x0F,(char)0xDB,(char)0x48 };
constexpr TUID kIEditControllerIID  = { (char)0xDC,(char)0xD7,(char)0xE5,(char)0x67,(char)0x1D,(char)0x42,(char)0x4B,(char)0x4E,(char)0x9E,(char)0x20,(char)0x68,(char)0x7A,(char)0x20,(char)0x98,(char)0xCB,(char)0x58 };
constexpr TUID kICompHandlerIID     = { (char)0xE0,(char)0x60,(char)0x00,(char)0x93,(char)0xB9,(char)0x73,(char)0x6C,(char)0x46,(char)0xAD,(char)0xE9,(char)0x21,(char)0xDC,(char)0x7A,(char)0xE2,(char)0x45,(char)0x06 };
constexpr TUID kIPlugViewIID        = { (char)0x5B,(char)0xC3,(char)0x39,(char)0xB2,(char)0xC1,(char)0x0B,(char)0x45,(char)0x3E,(char)0x9F,(char)0x84,(char)0x75,(char)0x7A,(char)0xE8,(char)0x95,(char)0x3D,(char)0x5E };
constexpr TUID kIPlugFrameIID       = { (char)0x67,(char)0xCD,(char)0x7E,(char)0x36,(char)0xB9,(char)0x00,(char)0xC2,(char)0x4C,(char)0xBD,(char)0xCB,(char)0x03,(char)0x87,(char)0xBA,(char)0x02,(char)0xBE,(char)0x71 };

bool iidEqual(const TUID a, const TUID b) { return std::memcmp(a, b, 16) == 0; }

class MemoryBStream : public IBStream {
public:
    tresult __stdcall queryInterface(const TUID _iid, void** obj) override {
        if (iidEqual(_iid, kFUnknownIID) || iidEqual(_iid, kIBStreamIID)) {
            if (obj) *obj = this;
            addRef();
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32_t __stdcall addRef() override { return ++refCount; }
    uint32_t __stdcall release() override {
        uint32_t r = --refCount;
        if (r == 0) delete this;
        return r;
    }
    tresult __stdcall read(void* buffer, int32_t numBytes, int32_t* numBytesRead) override {
        if (!buffer || pos >= data.size()) {
            if (numBytesRead) *numBytesRead = 0;
            return kResultOk;
        }
        size_t avail = data.size() - pos;
        size_t toRead = std::min<size_t>(avail, std::max<int32_t>(0, numBytes));
        std::memcpy(buffer, data.data() + pos, toRead);
        pos += toRead;
        if (numBytesRead) *numBytesRead = static_cast<int32_t>(toRead);
        return kResultOk;
    }
    tresult __stdcall write(void* buffer, int32_t numBytes, int32_t* numBytesWritten) override {
        if (!buffer || numBytes <= 0) {
            if (numBytesWritten) *numBytesWritten = 0;
            return kResultOk;
        }
        size_t endPos = pos + static_cast<size_t>(numBytes);
        if (endPos > data.size()) data.resize(endPos);
        std::memcpy(data.data() + pos, buffer, static_cast<size_t>(numBytes));
        pos = endPos;
        if (numBytesWritten) *numBytesWritten = numBytes;
        return kResultOk;
    }
    tresult __stdcall seek(int64_t offset, int32_t mode, int64_t* result) override {
        int64_t newPos = static_cast<int64_t>(pos);
        if (mode == 0) newPos = offset;
        else if (mode == 1) newPos += offset;
        else if (mode == 2) newPos = static_cast<int64_t>(data.size()) + offset;
        if (newPos < 0) newPos = 0;
        pos = static_cast<size_t>(newPos);
        if (result) *result = newPos;
        return kResultOk;
    }
    tresult __stdcall tell(int64_t* result) override {
        if (result) *result = static_cast<int64_t>(pos);
        return kResultOk;
    }
private:
    std::vector<uint8_t> data;
    size_t pos = 0;
    uint32_t refCount = 1;
};

class HostApplicationImpl : public FUnknown {
public:
    tresult __stdcall queryInterface(const TUID _iid, void** obj) override {
        if (iidEqual(_iid, kFUnknownIID) || iidEqual(_iid, kIHostApplicationIID)) {
            if (obj) *obj = this;
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32_t __stdcall addRef() override { return 1; }
    uint32_t __stdcall release() override { return 1; }
    virtual tresult __stdcall getName(char16_t* name) {
        if (name) {
            const char16_t title[] = u"HitHand Master";
            std::memcpy(name, title, sizeof(title));
        }
        return kResultOk;
    }
    virtual tresult __stdcall createInstance(TUID, TUID, void** obj) {
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
};

class ComponentHandlerImpl : public FUnknown {
public:
    tresult __stdcall queryInterface(const TUID _iid, void** obj) override {
        if (iidEqual(_iid, kFUnknownIID) || iidEqual(_iid, kICompHandlerIID)) {
            if (obj) *obj = this;
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32_t __stdcall addRef() override { return 1; }
    uint32_t __stdcall release() override { return 1; }
    virtual tresult __stdcall beginEdit(uint32_t) { return kResultOk; }
    virtual tresult __stdcall performEdit(uint32_t, double) { return kResultOk; }
    virtual tresult __stdcall endEdit(uint32_t) { return kResultOk; }
    virtual tresult __stdcall restartComponent(int32_t) { return kResultOk; }
};

class PlugFrameImpl : public IPlugFrame {
public:
    tresult __stdcall queryInterface(const TUID _iid, void** obj) override {
        if (iidEqual(_iid, kFUnknownIID) || iidEqual(_iid, kIPlugFrameIID)) {
            if (obj) *obj = this;
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32_t __stdcall addRef() override { return 1; }
    uint32_t __stdcall release() override { return 1; }
    tresult __stdcall resizeView(void* view, ViewRect* newSize) override {
        if (view && newSize) {
            reinterpret_cast<IPlugView*>(view)->onSize(newSize);
        }
        return kResultOk;
    }
};

static HostApplicationImpl g_hostApp;
static ComponentHandlerImpl g_compHandler;
static PlugFrameImpl g_plugFrame;

} // namespace

VST3Host::~VST3Host() { shutdown(); }
void VST3Host::init() { loadConfig(); rescanPlugins(); }
void VST3Host::shutdown() { for (size_t i = 0; i < kNumSlots; ++i) unloadPlugin(i); }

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
    std::sort(catalog.begin(), catalog.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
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
                        IAudioProcessor* proc = nullptr;
                        if (comp->queryInterface(kIAudioProcessorIID, reinterpret_cast<void**>(&proc)) == kResultOk && proc) {
                            ProcessSetup setup{ 0, 1, 4096, 48000.0 };
                            if (proc->setupProcessing(setup) != kResultOk) {
                                setup.symbolicSampleSize = 0;
                                proc->setupProcessing(setup);
                            }
                            comp->activateBus(0, 0, 0, 1);
                            comp->activateBus(0, 1, 0, 1);
                            comp->setActive(1);
                            proc->setProcessing(1);
                            proc->release();
                        }
                        if (comp->queryInterface(kIEditControllerIID, reinterpret_cast<void**>(&ctrl)) != kResultOk || !ctrl) {
                            TUID ctrlCid{};
                            if (comp->getControllerClassId(ctrlCid) == kResultOk) {
                                if (factory->createInstance(ctrlCid, kIEditControllerIID, reinterpret_cast<void**>(&ctrl)) == kResultOk && ctrl) {
                                    ctrl->initialize(&g_hostApp);
                                }
                            }
                        }
                        if (ctrl) {
                            ctrl->setComponentHandler(&g_compHandler);
                            auto* stream = new MemoryBStream();
                            if (comp->getState(stream) == kResultOk) {
                                stream->seek(0, 0, nullptr);
                                ctrl->setComponentState(stream);
                            }
                            stream->release();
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

    if (parentHwnd && view) attachSlotEditor(slotIndex, parentHwnd);
    return true;
}

void VST3Host::attachSlotEditor(size_t slotIndex, void* parentHwnd) {
    if (slotIndex >= kNumSlots || !parentHwnd) return;
    auto* view = reinterpret_cast<IPlugView*>(slots[slotIndex].plugViewPtr);
    if (!view) return;
    if (view->isPlatformTypeSupported("HWND") == kResultOk) {
        view->setFrame(&g_plugFrame);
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
        view->setFrame(nullptr);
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
        comp->setActive(0);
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
    if (globalBypass || !left || !right || frames == 0) return;
    for (size_t i = 0; i < kNumSlots; ++i) {
        if (slots[i].bypass || !slots[i].loaded || !slots[i].componentPtr) continue;
        auto* comp = reinterpret_cast<IComponent*>(slots[i].componentPtr);
        IAudioProcessor* proc = nullptr;
        if (comp->queryInterface(kIAudioProcessorIID, reinterpret_cast<void**>(&proc)) == kResultOk && proc) {
            if (proc->canProcessSampleSize(1) == kResultOk) {
                double* chans[2] = { left, right };
                AudioBusBuffers inBus{ 2, 0, { nullptr } };
                inBus.channelBuffers64 = chans;
                AudioBusBuffers outBus{ 2, 0, { nullptr } };
                outBus.channelBuffers64 = chans;
                ProcessData pdata{};
                pdata.processMode = 0;
                pdata.symbolicSampleSize = 1;
                pdata.numSamples = static_cast<int32_t>(frames);
                pdata.numInputs = 1;
                pdata.inputs = &inBus;
                pdata.numOutputs = 1;
                pdata.outputs = &outBus;
                proc->process(pdata);
            }
            proc->release();
        }
    }
}

}} // namespace HitHand::VST3
