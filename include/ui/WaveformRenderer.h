#pragma once

#include <vector>
#include <string>
#include <cstdint>

namespace hit_hand {

// ============================================================================
// Waveform Renderer - Direct2D аппаратно-ускоренная отрисовка
// ============================================================================
class WaveformRenderer {
public:
    struct Config {
        uint32_t width = 1920;
        uint32_t height = 1080;
        float zoomLevel = 1.0f;       // 1.0 = полный экран, <1.0 = зум
        bool showPeaks = true;        // Показать пиковые значения
        bool showRms = false;         // Показать RMS
        uint32_t peakColor = 0xFF00FF00; // Зеленый
        uint32_t rmsColor = 0xFF808080; // Серый
    };

    WaveformRenderer(const Config& config);
    
    // Кэширование пиков для плавного зума
    void cachePeaks(size_t sampleCount, const std::vector<float>& buffer);
    
    // Рендер вейвформы в Direct2D
    void renderDirect2D(ID2D1Factory* factory, ID2D1Bitmap* bitmap, 
                        const std::vector<float>& buffer, float zoomLevel);
    
    // Рендер пиковых значений
    void renderPeaks(ID2D1Factory* factory, ID2D1Bitmap* bitmap,
                     const std::vector<double>& peaks, uint32_t color);

private:
    Config config_;
    std::vector<float> peakCache_;
    std::vector<float> rmsCache_;
};

} // namespace hit_hand
