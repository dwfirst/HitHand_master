#pragma once
#include <d2d1.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <windows.h>

namespace HitHand { namespace Master {

// Рендер вейвформы через Direct2D
class Direct2DRenderer {
public:
    Direct2DRenderer();
    ~Direct2DRenderer();

    // Инициализация
    bool init(HWND hwnd);
    void shutdown();

    // Рендер вейвформы
    void render(ID2D1HwndRenderTarget* target, const float* buffer, uint32_t frames, int zoomLevel = 1);

    // Обновление пиков
    void updatePeaks(const std::vector<float>& peaks);

private:
    ID2D1Factory* factory = nullptr;
    ID2D1HwndRenderTarget* renderTarget = nullptr;
    IDWriteFactory* writeFactory = nullptr;
    
    // Цвета UI
    D2D1_COLOR_F backgroundColor = {0.106f, 0.106f, 0.106f, 1.0f}; // #181A1D
    D2D1_COLOR_F waveformColor = {0.302f, 0.894f, 0.706f, 1.0f}; // #4EE2B5
    D2D1_COLOR_F peakColor = {0.588f, 0.961f, 0.835f, 1.0f}; // #8FF5D6
};

// Рендерер анализаторов
class AnalyzerRenderer {
public:
    AnalyzerRenderer();
    ~AnalyzerRenderer();

    void render(ID2D1HwndRenderTarget* target, const float* buffer, uint32_t frames);

private:
    ID2D1Factory* factory = nullptr;
};

// Рендерер мастер-шины (фейдер + EQ)
class MasterRenderer {
public:
    MasterRenderer();
    ~MasterRenderer();

    void render(ID2D1HwndRenderTarget* target, float volumeDb, bool eqBypass, bool dim);

private:
    ID2D1Factory* factory = nullptr;
};

// Рендерер VST3 слотов
class PluginRenderer {
public:
    PluginRenderer();
    ~PluginRenderer();

    void render(ID2D1HwndRenderTarget* target, uint32_t slotIndex, bool bypass);

private:
    ID2D1Factory* factory = nullptr;
};

}} // namespace HitHand::Master