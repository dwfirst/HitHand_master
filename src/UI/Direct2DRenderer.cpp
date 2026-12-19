#include "Direct2DRenderer.h"
#include <algorithm>

namespace HitHand { namespace Master {

// Direct2DRenderer
Direct2DRenderer::Direct2DRenderer() = default;
Direct2DRenderer::~Direct2DRenderer() {
    if (factory) factory->Release();
    if (renderTarget) renderTarget->Release();
    if (writeFactory) writeFactory->Release();
}

bool Direct2DRenderer::init(HWND hwnd) {
    // Инициализация Direct2D
    D2D1_CREATE_FACTORY(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory);
    
    D2D1_HwndRenderTargetProperties rtProperties = {};
    D2D1_PIXEL_FORMAT pixelFormat = {};
    pixelFormat.format = DXGI_FORMAT_R8G8B8A8_UNORM;
    pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    
    D2D1_CREATE_HWNDCORETARGET(D2D1_RENDER_TARGET_PROPERTIES{
        .type = D2D1_RENDER_TARGET_TYPE_DEFAULT,
        .pixelSize = {0, 0},
        .dpiScale = GetDpiForWindow(hwnd),
        .softwareMode = false,
        .options = D2D1_RENDER_TARGET_OPTIONS{},
        .softwareAdapter = nullptr
    }, hwnd, &rtProperties, pixelFormat, &renderTarget);
    
    return true;
}

void Direct2DRenderer::shutdown() {
    if (renderTarget) {
        renderTarget->Release();
        renderTarget = nullptr;
    }
    if (factory) {
        factory->Release();
        factory = nullptr;
    }
}

void Direct2DRenderer::render(ID2D1HwndRenderTarget* target, const float* buffer, uint32_t frames, int zoomLevel) {
    // Отрисовка вейвформы через Direct2D
    // Цвета: мятный (#4EE2B5), темно-серый (#181A1D)
    
    if (!target || !buffer || frames == 0) return;

    // Очистка фона
    target->Clear(backgroundColor);

    // Рендер вейвформы (упрощённая версия)
    // В реальном проекте здесь будет:
    // - Отрисовка пиков и впадин
    // - Подсветка выделения
    // - Зумирование по X/Y
    // - Сетка для ориентации
    
    D2D1_GEOMETRY_FORMAT geometryFormat = D2D1_GEOMETRY_FORMAT_DEFAULT;
    D2D1_PATH_EMITTER pathEmiter = D2D1_PATH_EMITTER_TYPE_TYPE_2_FLOATS;
    
    // Пример отрисовки (упрощённо)
    // target->BeginFigure(...);
    // target->LineTo(...);
    // target::EndFigure(...);
}

void Direct2DRenderer::updatePeaks(const std::vector<float>& peaks) {
    // Обновление пикового уровня
    // В реальном проекте здесь будет обновление UI
}

// AnalyzerRenderer
AnalyzerRenderer::AnalyzerRenderer() = default;
AnalyzerRenderer::~AnalyzerRenderer() = default;

void AnalyzerRenderer::render(ID2D1HwndRenderTarget* target, const float* buffer, uint32_t frames) {
    // Рендер анализаторов (спектрограмма, VU метры)
    if (!target || !buffer || frames == 0) return;
    
    target->Clear(backgroundColor);
    // Отрисовка спектрограммы и VU метров
}

// MasterRenderer
MasterRenderer::MasterRenderer() = default;
MasterRenderer::~MasterRenderer() = default;

void MasterRenderer::render(ID2D1HwndRenderTarget* target, float volumeDb, bool eqBypass, bool dim) {
    // Рендер мастер-шины (фейдер + EQ)
    if (!target) return;
    
    target->Clear(backgroundColor);
    
    // Отрисовка фейдера
    // Отрисовка EQ полос
    // Отрисовка кнопок MONO, BYPASS, DIM
}

// PluginRenderer
PluginRenderer::PluginRenderer() = default;
PluginRenderer::~PluginRenderer() = default;

void PluginRenderer::render(ID2D1HwndRenderTarget* target, uint32_t slotIndex, bool bypass) {
    // Рендер VST3 слота
    if (!target) return;
    
    target->Clear(backgroundColor);
    
    // Отрисовка слота (иконка, название, кнопка bypass)
}

}} // namespace HitHand::Master
