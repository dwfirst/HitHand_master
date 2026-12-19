#include "../dsp/Dither.h"
#include <random>
#include <cmath>

namespace hit_hand {

void TpdDither::generatePinkNoise(std::vector<double>& noise, size_t length) {
    // Генерация розового шума (упрощенная)
    std::mt19937 gen(42); // Фиксированный seed для воспроизводимости
    std::normal_distribution<double> dist(0.0, 1.0);
    
    noise.resize(length);
    for (size_t i = 0; i < length; ++i) {
        noise[i] = dist(gen);
    }
}

double TpdDither::applyTpdf(double sample, double noise) const {
    // TPDF: треугольное распределение плотности вероятности
    // y = x + n, где n ~ triangular(-1, 0, 1)
    return sample + noise;
}

std::vector<uint16_t> TpdDither::dither24to16(const std::vector<double>& input) {
    std::vector<double> noise;
    generatePinkNoise(noise, input.size());
    
    std::vector<uint16_t> output;
    output.resize(input.size());
    
    for (size_t i = 0; i < input.size(); ++i) {
        // Применяем TPDF
        double dithered = applyTpdf(input[i], noise[i]);
        
        // Квантование в 16-bit
        int32_t scaled = static_cast<int32_t>(dithered * 8388608.0); // 24-bit scale
        uint16_t quantized = static_cast<uint16_t>(scaled & 0xFFFF);
        
        output[i] = quantized;
    }
    
    return output;
}

std::vector<uint32_t> TpdDither::dither24to24(const std::vector<double>& input) {
    std::vector<double> noise;
    generatePinkNoise(noise, input.size());
    
    std::vector<uint32_t> output;
    output.resize(input.size());
    
    for (size_t i = 0; i < input.size(); ++i) {
        double dithered = applyTpdf(input[i], noise[i]);
        
        // Квантование в 24-bit
        int32_t scaled = static_cast<int32_t>(dithered * 8388608.0);
        uint32_t quantized = static_cast<uint32_t>(scaled & 0xFFFFFF);
        
        output[i] = quantized;
    }
    
    return output;
}

std::vector<uint16_t> TpdDither::ditherFloatTo16(const std::vector<float>& input) {
    std::vector<double> noise;
    generatePinkNoise(noise, input.size());
    
    std::vector<uint16_t> output;
    output.resize(input.size());
    
    for (size_t i = 0; i < input.size(); ++i) {
        double dithered = applyTpdf(static_cast<double>(input[i]), noise[i]);
        
        // Квантование в 16-bit
        int16_t scaled = static_cast<int16_t>(dithered * 32768.0);
        uint16_t quantized = static_cast<uint16_t>(scaled & 0xFFFF);
        
        output[i] = quantized;
    }
    
    return output;
}

} // namespace hit_hand
