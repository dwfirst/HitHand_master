#pragma once
#include <vector>
#include <memory>

namespace HitHand { namespace VST3 {

// Хост для 3-слотового мастер-чейна
class VST3Host {
public:
    struct SlotConfig {
        std::string path;           // Путь к .vst3 файлу
        bool enabled = true;
        bool bypass = false;
    };

    VST3Host();
    ~VST3Host();

    void init();
    void shutdown();

    // Добавление слота
    bool addSlot(const SlotConfig& config);
    bool removeSlot(uint32_t index);

    // Включение/выключение слотов
    void setBypass(uint32_t index, bool bypass);
    void setEnabled(uint32_t index, bool enabled);

    // Получение слотов
    std::vector<SlotConfig> getSlots() const { return slots; }

private:
    std::vector<SlotConfig> slots;
    std::vector<std::unique_ptr<IAudioProcessor>> processors;
};

}} // namespace HitHand::VST3
