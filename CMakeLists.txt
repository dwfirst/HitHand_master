cmake_minimum_required(VERSION 3.16)
project(HitHand_Master VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_definitions(-D_WIN32_WINNT=0x0A00 -DUNICODE -D_UNICODE -DNOMINMAX -D_USE_MATH_DEFINES)
add_executable(HitHand_Master WIN32
    main.cpp
    resources.rc
    src/ASIO/ASIOHost.cpp
    src/AudioEngine/AudioEngine.cpp
    src/AudioEngine/MasterBus.cpp
    src/Core/BufferManager.cpp
    src/DSP/EQ3Band.cpp
    src/UI/Direct2DRenderer.cpp
    src/UI/MainWindow.cpp
    src/VST3/VST3Host.cpp
)
target_include_directories(HitHand_Master PRIVATE src)
target_link_libraries(HitHand_Master PRIVATE d2d1 dwrite winmm ole32 user32 gdi32 comdlg32 shell32)
