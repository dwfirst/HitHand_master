#pragma once

#include <vector>
#include <cstdint>

namespace hit_hand {

// ============================================================================
// TPDF Dithering - Треугольный дизеринг для 16/24-bit экспорта
// ============================================================================
class TpdDither {
public:
    // TPDF дизеринг для 24-bit -> 16-bit
    static std::vector<uint16_t> dither24to16(const std::vector<double>& input);
    
    // TPDF дизеринг для 24-bit -> 24-bit (для сохранения качества)
    static std::vector<uint32_t> dither24to24(const std::vector<double>& input);
    
    // TPDF дизеринг для 32-bit float -> 16-bit
    static std::vector<uint16_t> ditherFloatTo16(const std::vector<float>& input);

private:
    // Генератор шума (Pink noise approximation)
    static void generatePinkNoise(std::vector<double>& noise, size_t length);
    
    // TPDF алгоритм
    static double applyTpdf(double sample, double noise) const;
};

} // namespace hit_hand
