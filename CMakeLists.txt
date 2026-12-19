cmake_minimum_required(VERSION 3.16)
project(HitHand_Master VERSION 0.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

# Сборка под Win32/64-bit
if(WIN32)
    add_definitions(-D_WIN32_WINNT=0x0601 -DUNICODE -D_UNICODE)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Включаем ASIO SDK через FetchContent
include(FetchContent)
FetchContent_Declare(
    SteinbergASIOSDK
    GIT_REPOSITORY https://github.com/SteinbergMedia/ASIO.git
    GIT_TAG v2.4.0
)
FetchContent_MakeAvailable(SteinbergASIOSDK)

# Включаем VST3 SDK
FetchContent_Declare(
    SteinbergVST3SDK
    GIT_REPOSITORY https://github.com/SteinbergMedia/VST3.git
    GIT_TAG v3.7.0
)
FetchContent_MakeAvailable(SteinbergVST3SDK)

# Включаем miniaudio для WASAPI fallback
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG v0.12.1
)
FetchContent_MakeAvailable(miniaudio)

# Включаем dr_wav / dr_mp3 для декодинга
FetchContent_Declare(
    dr_libs
    GIT_REPOSITORY https://github.com/mackron/dr_libs.git
    GIT_TAG v0.12.3
)
FetchContent_MakeAvailable(dr_libs)

# Включаем LAME для MP3
FetchContent_Declare(
    lame
    GIT_REPOSITORY https://github.com/mstorero/lame.git
    GIT_TAG 3.100
)
FetchContent_MakeAvailable(lame)

# Включаем ImGui для UI
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.90
)
set(IMGUI_IMPL_OPENGL_ENABLED OFF CACHE BOOL "" FORCE)
set(IMGUI_ENABLE_FREETYPE OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(imgui)

# Основной проект с новой архитектурой
add_executable(HitHand_Master
    src/main.cpp
    src/core/AudioDocument.cpp
    src/core/BufferManager.cpp
    src/core/PieceTable.cpp
    src/core/UndoStack.cpp
    src/asio/AsioHost.cpp
    src/vst3/Vst3PluginChain.cpp
    src/dsp/Equalizer.cpp
    src/dsp/Dither.cpp
    src/ui/WaveformRenderer.cpp
)

# Подключаем все зависимости
target_link_libraries(HitHand_Master PRIVATE
    miniaudio
    dr_libs::drwav
    dr_libs::drmp3
    dr_libs::drflac
    lame
    imgui::imgui
    Steinberg::ASIO
    Steinberg::VST3
)

# Оптимизация для релиза
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(HitHand_Master PRIVATE /O2 /DNDEBUG)
endif()

# Установка
install(TARGETS HitHand_Master BUNDLE DESTINATION bin)
