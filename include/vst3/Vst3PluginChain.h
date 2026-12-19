#pragma once

#include <vector>
#include <memory>
#include <string>

namespace hit_hand {

// ============================================================================
// VST3 Plugin Chain - 3-slot master chain с IPlugView
// ============================================================================
class Vst3PluginChain {
public:
    struct Slot {
        std::string name;
        void* vstInstance = nullptr;
        IPlugView* view = nullptr;
        bool bypass = false;
        float latencyCompensation = 0.0f; // PDC компенсация
    };

    Vst3PluginChain();
    ~Vst3PluginChain();
    
    // Загрузка бандла VST3 (.vst3)
    bool loadBundle(const std::string& bundlePath);
    
    // Загрузка отдельного VST3 плагина
    bool loadPlugin(const std::string& pluginPath, const std::string& name = "");
    
    // Получить количество слотов
    size_t slotCount() const { return slots_.size(); }
    
    // Получить слот по индексу
    const Slot& getSlot(size_t index) const { return slots_[index]; }
    
    // Включить/выключить обход плагина
    void setBypass(size_t index, bool bypass);
    
    // Обход всех плагинов (с PDC компенсацией)
    void bypassAll();
    
    // Применение цепочки к буферу
    std::vector<float> process(const std::vector<float>& input, size_t frames);
    
    // Рендер выделенного участка в цепочку
    std::vector<float> renderSelection(const std::vector<float>& input, 
                                       size_t startFrame, size_t length);

private:
    std::vector<Slot> slots_;
};

} // namespace hit_hand
