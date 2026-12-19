#include "VST3Host.h"
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "pluginterfaces/gui/iplugview.h"

#include <windows.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;
using namespace Steinberg;
using namespace Steinberg::Vst;

namespace HitHand { namespace VST3 {

namespace {

class MemoryBStream : public IBStream {
public:
    tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override {
        if (FUnknownPrivate::iidEqual(_iid, FUnknown::iid) || FUnknownPrivate::iidEqual(_iid, IBStream::iid)) {
            if (obj) *obj = this;
            addRef();
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return ++refCount; }
    uint32 PLUGIN_API release() override {
        uint32 r = --refCount;
        if (r == 0) delete this;
        return r;
    }
    tresult PLUGIN_API read(void* buffer, int32 numBytes, int32* numBytesRead) override {
        if (!buffer || pos >= data.size()) {
            if (numBytesRead) *numBytesRead = 0;
            return kResultOk;
        }
        size_t avail = data.size() - pos;
        size_t toRead = std::min<size_t>(avail, std::max<int32>(0, numBytes));
        std::memcpy(buffer, data.data() + pos, toRead);
        pos += toRead;
        if (numBytesRead) *numBytesRead = static_cast<int32>(toRead);
        return kResultOk;
    }
    tresult PLUGIN_API write(void* buffer, int32 numBytes, int32* numBytesWritten) override {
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
    tresult PLUGIN_API seek(int64 offset, int32 mode, int64* result) override {
        int64 newPos = static_cast<int64>(pos);
        if (mode == kIBSeekSet) newPos = offset;
        else if (mode == kIBSeekCur) newPos += offset;
        else if (mode == kIBSeekEnd) newPos = static_cast<int64>(data.size()) + offset;
        if (newPos < 0) newPos = 0;
        pos = static_cast<size_t>(newPos);
        if (result) *result = newPos;
        return kResultOk;
    }
    tresult PLUGIN_API tell(int64* result) override {
        if (result) *result = static_cast<int64>(pos);
        return kResultOk;
    }
private:
    std::vector<uint8_t> data;
    size_t pos = 0;
    uint32 refCount = 1;
};

class HostApplication : public IHostApplication {
public:
    tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override {
        if (FUnknownPrivate::iidEqual(_iid, FUnknown::iid) || FUnknownPrivate::iidEqual(_iid, IHostApplication::iid)) {
            if (obj) *obj = this;
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API getName(String128 name) override {
        const char16_t title[] = u"HitHand Master";
        std::memcpy(name, title, sizeof(title));
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(TUID, TUID, void** obj) override {
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
};

class ComponentHandler : public IComponentHandler {
public:
    tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override {
        if (FUnknownPrivate::iidEqual(_iid, FUnknown::iid) || FUnknownPrivate::iidEqual(_iid, IComponentHandler::iid)) {
            if (obj) *obj = this;
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit(ParamID, ParamValue) override { return kResultOk; }
    tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
};

class PlugFrame : public IPlugFrame {
public:
    tresult PLUGIN_API queryInterface(const TUID _iid, void** obj) override {
        if (FUnknownPrivate::iidEqual(_iid, FUnknown::iid) || FUnknownPrivate::iidEqual(_iid, IPlugFrame::iid)) {
            if (obj) *obj = this;
            return kResultOk;
        }
        if (obj) *obj = nullptr;
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API resizeView(IPlugView* view, ViewRect* newSize) override {
        if (view && newSize) {
            view->onSize(newSize);
        }
        return kResultOk;
    }
};

static HostApplication g_hostApp;
static ComponentHandler g_compHandler;
static PlugFrame g_plugFrame;

} // namespace

VST3Host::~VST3Host() { shutdown(); }

void VST3Host::init() { loadConfig(); rescanPlugins(); }

void VST3Host::shutdown() {
    for (size_t i = 0; i < kNumSlots; ++i) unloadPlugin(i);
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

    using InitDllFn = bool(PLUGIN_API*)();
    if (auto initFn = reinterpret_cast<InitDllFn>(GetProcAddress(mod, "InitDll"))) initFn();

    using GetFactoryFn = IPluginFactory*(PLUGIN_API*)();
    auto getFactory = reinterpret_cast<GetFactoryFn>(GetProcAddress(mod, "GetPluginFactory"));
    IComponent* comp = nullptr;
    IEditController* ctrl = nullptr;
    IPlugView* view = nullptr;

    if (getFactory) {
        if (IPluginFactory* factory = getFactory()) {
            int32 count = factory->countClasses();
            for (int32 i = 0; i < count; ++i) {
                PClassInfo info{};
                if (factory->getClassInfo(i, &info) == kResultOk && std::strcmp(info.category, kVstAudioEffectClass) == 0) {
                    if (factory->createInstance(info.cid, IComponent::iid, reinterpret_cast<void**>(&comp)) == kResultOk && comp) {
                        comp->initialize(&g_hostApp);
                        IAudioProcessor* proc = nullptr;
                        if (comp->queryInterface(IAudioProcessor::iid, reinterpret_cast<void**>(&proc)) == kResultOk && proc) {
                            ProcessSetup setup{ kRealtime, kSample64, 4096, 48000.0 };
                            if (proc->setupProcessing(setup) != kResultOk) {
                                setup.symbolicSampleSize = kSample32;
                                proc->setupProcessing(setup);
                            }
                            comp->activateBus(kAudio, kInput, 0, true);
                            comp->activateBus(kAudio, kOutput, 0, true);
                            comp->setActive(true);
                            proc->setProcessing(true);
                            proc->release();
                        }
                        if (comp->queryInterface(IEditController::iid, reinterpret_cast<void**>(&ctrl)) != kResultOk || !ctrl) {
                            TUID ctrlCid{};
                            if (comp->getControllerClassId(ctrlCid) == kResultOk) {
                                if (factory->createInstance(ctrlCid, IEditController::iid, reinterpret_cast<void**>(&ctrl)) == kResultOk && ctrl) {
                                    ctrl->initialize(&g_hostApp);
                                }
                            }
                        }
                        if (ctrl) {
                            ctrl->setComponentHandler(&g_compHandler);
                            auto* stream = new MemoryBStream();
                            if (comp->getState(stream) == kResultOk) {
                                stream->seek(0, IBStream::kIBSeekSet, nullptr);
                                ctrl->setComponentState(stream);
                            }
                            stream->release();
                            view = ctrl->createView(ViewType::kEditor);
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
    if (view->isPlatformTypeSupported(kPlatformTypeHWND) == kResultOk) {
        view->setFrame(&g_plugFrame);
        view->attached(parentHwnd, kPlatformTypeHWND);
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
        comp->setActive(false);
        comp->terminate();
        comp->release();
    }
    if (slots[slotIndex].moduleHandle) {
        HMODULE mod = reinterpret_cast<HMODULE>(slots[slotIndex].moduleHandle);
        using ExitDllFn = bool(PLUGIN_API*)();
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
        if (comp->queryInterface(IAudioProcessor::iid, reinterpret_cast<void**>(&proc)) == kResultOk && proc) {
            if (proc->canProcessSampleSize(kSample64) == kResultOk) {
                double* chans[2] = { left, right };
                AudioBusBuffers inBus{ 2, 0, { chans } };
                AudioBusBuffers outBus{ 2, 0, { chans } };
                ProcessData pdata{};
                pdata.processMode = kRealtime;
                pdata.symbolicSampleSize = kSample64;
                pdata.numSamples = static_cast<int32>(frames);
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
