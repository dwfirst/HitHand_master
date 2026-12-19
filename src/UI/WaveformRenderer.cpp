#include "../ui/WaveformRenderer.h"
#include <algorithm>

namespace hit_hand {

WaveformRenderer::WaveformRenderer(const Config& config) : config_(config) {
    // Инициализация кэшей
    peakCache_.reserve(1024 * 1024); // 1M сэмплов
    rmsCache_.reserve(1024 * 1024);
}

void WaveformRenderer::cachePeaks(size_t sampleCount, const std::vector<float>& buffer) {
    peakCache_.clear();
    peakCache_.resize(sampleCount);
    
    // Поиск пиковых значений
    for (size_t i = 0; i < sampleCount; ++i) {
        float absSample = std::abs(buffer[i]);
        if (absSample > peakCache_[i]) {
            peakCache_[i] = absSample;
        }
    }
}

void WaveformRenderer::renderDirect2D(ID2D1Factory* factory, ID2D1Bitmap* bitmap,
                                      const std::vector<float>& buffer, float zoomLevel) {
    // Рендер вейвформы в Direct2D
    // 1. Создание ID2D1GraphicsContext
    // 2. Отрисовка волны с учетом зума
    // 3. Кэширование пиков для быстрой отрисовки
    
    // Упрощенная реализация
}

void WaveformRenderer::renderPeaks(ID2D1Factory* factory, ID2D1Bitmap* bitmap,
                                   const std::vector<double>& peaks, uint32_t color) {
    // Рендер пиковых значений
    // Упрощенная реализация
}

} // namespace hit_hand