#pragma once

#include <vector>
#include <cstdint>

namespace hit_hand {

// ============================================================================
// 3-Band Mastering EQ - Low/Mid/High с точной калибровкой
// ============================================================================
class Equalizer {
public:
    struct Band {
        float frequency;   // Частота в Hz
        float gain;        // Громкость в dB
        float q;           // Q factor (ширина фильтра)
        bool active = true;
    };

    struct Config {
        // Low band - глубокие частоты
        Band low = {40.0f, 0.0f, 1.5f};  // 40 Hz, ±6 dB
        
        // Mid band - средние частоты  
        Band mid = {2500.0f, 0.0f, 0.8f}; // 2.5 kHz, Q=0.8
        
        // High band - высокие частоты
        Band high = {14000.0f, 0.0f, 1.2f}; // 14 kHz
    };

    Equalizer(const Config& config);
    
    // Обработка буфера (64-bit float тракт)
    std::vector<double> process(const std::vector<float>& input);
    
    // Установить громкость полосы
    void setGain(size_t bandIndex, float gainDb);
    
    // Включить/выключить полосу
    void setActive(size_t bandIndex, bool active);
    
    // Получить текущую конфигурацию
    const Config& getConfig() const { return config_; }

private:
    Config config_;
    
    // Внутренняя обработка полос
    void processLow(std::vector<double>& buffer) const;
    void processMid(std::vector<double>& buffer) const;
    void processHigh(std::vector<double>& buffer) const;
    
    // Преобразование dB в линейный коэффициент
    float dbToGain(float gainDb) const;
};

// ============================================================================
// Mono Compander - Для кнопки MONO мастер-шины
// ============================================================================
class MonoCompander {
public:
    struct Config {
        float compensation = -3.0f; // -3 dB или -6 dB
    };

    MonoCompander(const Config& config);
    
    // Суммирование L+R с компенсацией
    std::vector<float> sumStereoToMono(const std::vector<std::vector<float>>& stereo, size_t frames);

private:
    Config config_;
};

} // namespace hit_hand
