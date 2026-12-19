#pragma once
#include <memory>
#include <string>
#include <functional>

namespace HitHand { namespace Master {

// Главное окно (4-зонная сетка)
class MainWindow {
public:
    enum class Zone {
        WAVEFORM,       // Верхний центр — вейвформа
        PLUGINS,        // Нижний центр — VST3 слоты
        ANALYZERS,      // Правый верх — анализаторы
        MASTER           // Правый низ — фейдер + EQ + VST bypass
    };

    MainWindow();
    ~MainWindow();

    void init(const std::string& title = "HitHand Master v0.1");
    void shutdown();

    // Управление зонами
    void setZoneHeight(Zone zone, int height);
    void resize(int width, int height);

    // Обработчики событий
    using MouseCallback = std::function<void(int x, int y, Zone zone, int button)>;
    void onMouseMove(MouseCallback callback);
    void onMouseClick(MouseCallback callback);

    // UI элементы
    void setWaveformRenderer(std::unique_ptr<WaveformRenderer> renderer);
    void setPluginViewRenderers(const std::vector<std::unique_ptr<PluginView>>& renderers);
    void setAnalyzerView(std::unique_ptr<AnalyzerView> analyzer);
    void setMasterView(std::unique_ptr<MasterView> master);

private:
    void onResize(int w, int h);
    void render();

    struct ZoneLayout {
        Zone zone;
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };

    std::string title;
    std::vector<ZoneLayout> zones;
    MouseCallback mouseMoveCallback;
    MouseCallback mouseClickCallback;
};

}} // namespace HitHand::Master
