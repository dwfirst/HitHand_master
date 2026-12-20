cmake_minimum_required(VERSION 3.20)
project(HitHand_Master VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal macOS architectures" FORCE)

    set_source_files_properties(src/AudioEngine/AudioEngine.cpp PROPERTIES LANGUAGE OBJCXX)
    add_executable(HitHand_Master MACOSX_BUNDLE
        src/ASIO/MacAudioHost.mm
        src/AudioEngine/AudioEngine.cpp
        src/UI/MacMainWindow.mm
        src/UI/MacRenderer.mm
        src/Core/BufferManager.cpp
        src/DSP/EQ3Band.cpp
        src/DSP/MasteringRack.cpp
        src/AudioEngine/MasterBus.cpp
    )
    target_include_directories(HitHand_Master PRIVATE src)
    target_compile_options(HitHand_Master PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
    target_link_libraries(HitHand_Master PRIVATE
        "-framework Cocoa"
        "-framework QuartzCore"
        "-framework CoreGraphics"
        "-framework CoreText"
        "-framework CoreAudio"
        "-framework AudioToolbox"
        "-framework AudioUnit"
    )
    set_target_properties(HitHand_Master PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "HitHand Master"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.hithand.master"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        OUTPUT_NAME "HitHand_Master"
    )
else()
add_executable(HitHand_Master WIN32
    main.cpp
    resources.rc
    src/Core/BufferManager.cpp
    src/DSP/EQ3Band.cpp
    src/DSP/MasteringRack.cpp
    src/ASIO/ASIOHost.cpp
    src/AudioEngine/MasterBus.cpp
    src/AudioEngine/AudioEngine.cpp
    src/UI/Direct2DRenderer.cpp
    src/UI/MainWindow.cpp
)

target_include_directories(HitHand_Master PRIVATE src)

target_compile_definitions(HitHand_Master PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _USE_MATH_DEFINES
)

if(MSVC)
    target_compile_options(HitHand_Master PRIVATE /W4 /permissive- /EHsc)
endif()

target_link_libraries(HitHand_Master PRIVATE
    d2d1
    dwrite
    winmm
    ole32
    uuid
    comdlg32
    shell32
    mfplat
    mfreadwrite
    mfuuid
    shlwapi
)
endif()
