#include "MainWindow.h"
#include <windowsx.h>
#include <commdlg.h>
#include <algorithm>
#include <cmath>

namespace HitHand { namespace UI {

namespace {
enum MenuCmd : WORD {
    ID_FILE_OPEN = 1001,
    ID_FILE_SAVE = 1002,
    ID_FILE_TEST = 1003,
    ID_FILE_EXIT = 1004,
    ID_TRANS_PLAY = 2001,
    ID_TRANS_STOP = 2002,
    ID_MSTR_RESET_EQ = 3001,
    ID_MSTR_EQ_BYP = 3002,
    ID_MSTR_MONO = 3003,
    ID_MSTR_DIM = 3004,
    ID_MSTR_VST_BYP = 3005,
    ID_SLOT_LOAD_1 = 4001,
    ID_SLOT_LOAD_2 = 4002,
    ID_SLOT_LOAD_3 = 4003
};

bool ptInRectF(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::string wideToUtf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    std::string out(len > 0 ? len - 1 : 0, '\0');
    if (len > 1) WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), len, nullptr, nullptr);
    return out;
}
} // namespace

MainWindow::~MainWindow() {
    renderer.shutdown();
}

bool MainWindow::create(HINSTANCE hInstance, Master::AudioEngine* enginePtr, int nCmdShow) {
    engine = enginePtr;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &MainWindow::staticWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); HICON hIco = LoadIconW(hInstance, MAKEINTRESOURCEW(101)); if (!hIco) hIco = LoadIconW(nullptr, IDI_APPLICATION); wc.hIcon = hIco; wc.hIconSm = hIco;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); wc.lpszClassName = L"HitHandMasterConsoleClass";
    RegisterClassExW(&wc);

    hwnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"HitHand Master // 64-Bit Analog Mastering Console",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1180, 680,
        nullptr, nullptr, hInstance, this
    );
    if (!hwnd) { MessageBoxW(nullptr, L"CreateWindowExW failed", L"HitHand Master", MB_ICONERROR); return false; }

    buildMainMenu();
    if (!renderer.init(hwnd)) { MessageBoxW(nullptr, L"Direct2D renderer init failed", L"HitHand Master", MB_ICONERROR); return false; }

    SetTimer(hwnd, 1, 16, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    return true;
}

void MainWindow::buildMainMenu() {
    HMENU hMenuBar = CreateMenu();

    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, ID_FILE_OPEN, L"&Open Audio WAV...\tCtrl+O");
    AppendMenuW(hFile, MF_STRING, ID_FILE_SAVE, L"&Save 24-Bit Master WAV...\tCtrl+S");
    AppendMenuW(hFile, MF_STRING, ID_FILE_TEST, L"Generate &Reference Tone");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, ID_FILE_EXIT, L"E&xit\tAlt+F4");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hFile), L"&File");

    HMENU hTrans = CreatePopupMenu();
    AppendMenuW(hTrans, MF_STRING, ID_TRANS_PLAY, L"&Play / Pause\tSpace");
    AppendMenuW(hTrans, MF_STRING, ID_TRANS_STOP, L"&Stop & Rewind");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hTrans), L"&Transport");

    HMENU hMaster = CreatePopupMenu();
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_RESET_EQ, L"&Reset 3-Band EQ");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_EQ_BYP, L"Toggle &EQ Bypass");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_MONO, L"Toggle &MONO (-3 dB)");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_DIM, L"Toggle &DIM (-20 dB)");
    AppendMenuW(hMaster, MF_STRING, ID_MSTR_VST_BYP, L"Toggle &All VST3 Bypass");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hMaster), L"&Master");

    HMENU hSlots = CreatePopupMenu();
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_LOAD_1, L"Load VST3 &Slot 1...");
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_LOAD_2, L"Load VST3 &Slot 2...");
    AppendMenuW(hSlots, MF_STRING, ID_SLOT_LOAD_3, L"Load VST3 &Slot 3...");
    AppendMenuW(hMenuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(hSlots), L"&Slots");

    SetMenu(hwnd, hMenuBar);
}

int MainWindow::runMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK MainWindow::staticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self)); return DefWindowProcW(hwnd, msg, wParam, lParam);
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->handleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            renderer.resize(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_TIMER:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            if (engine) renderer.render(*engine);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND:
            handleCommand(LOWORD(wParam));
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_SPACE && engine) { engine->togglePlay(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'O') { openWavDialog(); return 0; }
            if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'S') { saveWavDialog(); return 0; }
            break;
        case WM_LBUTTONDOWN:
            SetCapture(hwnd);
            handleMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false);
            return 0;
        case WM_RBUTTONDOWN:
            handleMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true);
            return 0;
        case WM_MOUSEMOVE:
            handleMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONUP:
            draggingFader = false;
            scrubbingWave = false;
            ReleaseCapture();
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            handleMouseWheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void MainWindow::handleCommand(WORD cmdId) {
    if (!engine) return;
    auto& bus = engine->getMasterBus();
    switch (cmdId) {
        case ID_FILE_OPEN: openWavDialog(); break;
        case ID_FILE_SAVE: saveWavDialog(); break;
        case ID_FILE_TEST: engine->loadTestSignal(); break;
        case ID_FILE_EXIT: DestroyWindow(hwnd); break;
        case ID_TRANS_PLAY: engine->togglePlay(); break;
        case ID_TRANS_STOP: engine->stop(); break;
        case ID_MSTR_RESET_EQ:
            bus.getEQ().setLowShelf(40.0, 0.0);
            bus.getEQ().setMidBell(2500.0, 0.0, 0.8);
            bus.getEQ().setHighShelf(14000.0, 0.0);
            break;
        case ID_MSTR_EQ_BYP: bus.getEQ().setBypass(!bus.getEQ().isBypassed()); break;
        case ID_MSTR_MONO: bus.setMono(!bus.isMono()); break;
        case ID_MSTR_DIM: bus.setDim(!bus.isDim()); break;
        case ID_MSTR_VST_BYP: bus.getVST3().setGlobalBypass(!bus.getVST3().isGlobalBypassed()); break;
        case ID_SLOT_LOAD_1: openVstDialog(0); break;
        case ID_SLOT_LOAD_2: openVstDialog(1); break;
        case ID_SLOT_LOAD_3: openVstDialog(2); break;
    }
}

void MainWindow::handleMouseDown(int x, int y, bool rightButton) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    auto& bus = engine->getMasterBus();

    if (!rightButton && ptInRectF(fx, fy, L.topWaveform)) {
        scrubbingWave = true;
        handleMouseMove(x, y);
        return;
    }
    if (!rightButton && ptInRectF(fx, fy, L.btnPlay)) { engine->togglePlay(); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnStop)) { engine->stop(); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnEqBypass)) { bus.getEQ().setBypass(!bus.getEQ().isBypassed()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnMono)) { bus.setMono(!bus.isMono()); return; }
    if (!rightButton && ptInRectF(fx, fy, L.btnDim)) { bus.setDim(!bus.isDim()); return; }

    double delta = rightButton ? -0.5 : 0.5;
    if (ptInRectF(fx, fy, L.btnEqLow)) {
        bus.getEQ().setLowShelf(40.0, std::clamp(bus.getEQ().getLowGain() + delta, -6.0, 6.0));
        return;
    }
    if (ptInRectF(fx, fy, L.btnEqMid)) {
        bus.getEQ().setMidBell(2500.0, std::clamp(bus.getEQ().getMidGain() + delta, -6.0, 6.0), 0.8);
        return;
    }
    if (ptInRectF(fx, fy, L.btnEqHigh)) {
        bus.getEQ().setHighShelf(14000.0, std::clamp(bus.getEQ().getHighGain() + delta, -6.0, 6.0));
        return;
    }

    D2D1_RECT_F faderHit = D2D1::RectF(L.faderTrack.left - 14.0f, L.faderTrack.top - 12.0f, L.faderTrack.right + 14.0f, L.faderTrack.bottom + 12.0f);
    if (ptInRectF(fx, fy, faderHit)) {
        if (rightButton) {
            bus.getFader().setVolumeDb(0.0);
        } else {
            draggingFader = true;
            updateFaderFromY(fy);
        }
        return;
    }

    for (size_t i = 0; i < 3; ++i) {
        if (ptInRectF(fx, fy, L.slotBypassRects[i])) {
            bus.getVST3().setBypass(i, !bus.getVST3().isBypassed(i));
            return;
        }
        if (ptInRectF(fx, fy, L.slotRects[i])) {
            if (rightButton) bus.getVST3().unloadPlugin(i);
            else openVstDialog(i);
            return;
        }
    }
}

void MainWindow::handleMouseMove(int x, int y) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    if (draggingFader) {
        updateFaderFromY(static_cast<float>(y));
    } else if (scrubbingWave) {
        float wfLeft = L.topWaveform.left + 12.0f;
        float wfRight = L.topWaveform.right - 12.0f;
        float ratio = std::clamp((static_cast<float>(x) - wfLeft) / std::max(1.0f, wfRight - wfLeft), 0.0f, 1.0f);
        engine->setPlayhead(static_cast<size_t>(ratio * engine->getTotalFrames()));
    }
}

void MainWindow::handleMouseWheel(int x, int y, short delta) {
    if (!engine) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    double step = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.1 : 0.5;
    double dir = (delta > 0) ? step : -step;
    auto& bus = engine->getMasterBus();

    if (ptInRectF(fx, fy, L.btnEqLow)) {
        bus.getEQ().setLowShelf(40.0, std::clamp(bus.getEQ().getLowGain() + dir, -6.0, 6.0));
    } else if (ptInRectF(fx, fy, L.btnEqMid)) {
        bus.getEQ().setMidBell(2500.0, std::clamp(bus.getEQ().getMidGain() + dir, -6.0, 6.0), 0.8);
    } else if (ptInRectF(fx, fy, L.btnEqHigh)) {
        bus.getEQ().setHighShelf(14000.0, std::clamp(bus.getEQ().getHighGain() + dir, -6.0, 6.0));
    } else if (ptInRectF(fx, fy, L.leftMaster)) {
        bus.getFader().setVolumeDb(bus.getFader().getVolumeDb() + dir);
    }
}

void MainWindow::updateFaderFromY(float y) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ConsoleLayout L = renderer.computeLayout(static_cast<float>(rc.right), static_cast<float>(rc.bottom));
    float norm = 1.0f - std::clamp((y - L.faderTrack.top) / std::max(1.0f, L.faderTrack.bottom - L.faderTrack.top), 0.0f, 1.0f);
    double db = -60.0 + norm * 66.0;
    engine->getMasterBus().getFader().setVolumeDb(db);
}

void MainWindow::openWavDialog() {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"WAV Audio (*.wav)\0*.wav\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn) && engine) {
        engine->loadFile(wideToUtf8(fileBuf));
    }
}

void MainWindow::saveWavDialog() {
    wchar_t fileBuf[MAX_PATH] = L"HitHand_Master_24bit.wav";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"24-Bit WAV Audio (*.wav)\0*.wav\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"wav";
    ofn.Flags = OFN_OVERWRITEPROMPT;
    if (GetSaveFileNameW(&ofn) && engine) {
        engine->saveMasterFile(wideToUtf8(fileBuf));
    }
}

void MainWindow::openVstDialog(size_t slotIndex) {
    wchar_t fileBuf[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"VST3 Plugins (*.vst3)\0*.vst3\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn) && engine) {
        engine->getMasterBus().getVST3().loadPlugin(slotIndex, wideToUtf8(fileBuf));
    }
}

}} // namespace HitHand::UI


