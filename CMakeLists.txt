cmake_minimum_required(VERSION 3.21)
project(Hoshi VERSION 4.3.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
# Ressources compressées en zlib : compatible avec un Qt compilé sans zstd (build Windows statique).
set(CMAKE_AUTORCC_OPTIONS "--no-zstd")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent)
# Qt 6.10 et suivants : les modules privés (QZipReader) se demandent à part.
find_package(Qt6 QUIET COMPONENTS CorePrivate GuiPrivate)

set(SOURCES
    src/main.cpp
    src/core/Paths.cpp src/core/Paths.h
    src/core/Registry.cpp src/core/Registry.h
    src/core/Settings.cpp src/core/Settings.h
    src/core/RomDetector.cpp src/core/RomDetector.h
    src/core/Library.cpp src/core/Library.h
    src/core/Scanner.cpp src/core/Scanner.h
    src/core/Launcher.cpp src/core/Launcher.h
    src/core/CoopKit.cpp src/core/CoopKit.h
    src/core/AppInfo.h
    src/core/Lang.cpp src/core/Lang.h
    src/core/Net.cpp src/core/Net.h
    src/core/Archive.cpp src/core/Archive.h
    src/core/Tools.cpp src/core/Tools.h
    src/core/HardwareInfo.cpp src/core/HardwareInfo.h
    src/core/GameBoost.cpp src/core/GameBoost.h
    src/core/FpsMonitor.cpp src/core/FpsMonitor.h
    src/core/PcChecker.cpp src/core/PcChecker.h
    src/core/Emulators.cpp src/core/Emulators.h
    src/core/Saves.cpp src/core/Saves.h
    src/core/Organizer.cpp src/core/Organizer.h
    src/core/SelfUpdate.cpp src/core/SelfUpdate.h
    src/core/CoverManager.cpp src/core/CoverManager.h
    src/core/Gamepad.cpp src/core/Gamepad.h
    src/ui/Theme.cpp src/ui/Theme.h
    src/ui/GameDelegate.cpp src/ui/GameDelegate.h
    src/ui/Sidebar.cpp src/ui/Sidebar.h
    src/ui/HeroBand.cpp src/ui/HeroBand.h
    src/ui/HomePage.cpp src/ui/HomePage.h
    src/ui/Backdrop.cpp src/ui/Backdrop.h
    src/ui/SystemPage.cpp src/ui/SystemPage.h
    src/ui/PerfOverlay.cpp src/ui/PerfOverlay.h
    src/ui/BoostPanel.cpp src/ui/BoostPanel.h
    src/ui/IntroOverlay.cpp src/ui/IntroOverlay.h
    src/ui/FullscreenHint.cpp src/ui/FullscreenHint.h
    src/ui/FlowLayout.cpp src/ui/FlowLayout.h
    src/ui/OrganizeDialog.cpp src/ui/OrganizeDialog.h
    src/ui/WelcomeDialog.cpp src/ui/WelcomeDialog.h
    src/ui/DetailsPanel.cpp src/ui/DetailsPanel.h
    src/ui/EmulatorsPage.cpp src/ui/EmulatorsPage.h
    src/ui/SavesPage.cpp src/ui/SavesPage.h
    src/ui/SettingsPage.cpp src/ui/SettingsPage.h
    src/ui/MainWindow.cpp src/ui/MainWindow.h
    resources/hoshi.qrc
)
if(WIN32)
    list(APPEND SOURCES resources/hoshi.rc)
endif()

if(APPLE)
    # Icône de l'application, copiée dans Hoshi.app/Contents/Resources.
    set(HOSHI_ICNS ${CMAKE_SOURCE_DIR}/resources/hoshi.icns)
    set_source_files_properties(${HOSHI_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    list(APPEND SOURCES ${HOSHI_ICNS})
endif()

qt_add_executable(Hoshi WIN32 MACOSX_BUNDLE ${SOURCES})
target_compile_definitions(Hoshi PRIVATE HOSHI_VERSION="${PROJECT_VERSION}")
if(APPLE)
    set_target_properties(Hoshi PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "Hoshi"
        MACOSX_BUNDLE_GUI_IDENTIFIER "app.hoshi.launcher"
        MACOSX_BUNDLE_ICON_FILE "hoshi.icns"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "Hoshi")
endif()
target_link_libraries(Hoshi PRIVATE Qt6::Core Qt6::CorePrivate Qt6::Gui Qt6::GuiPrivate Qt6::Widgets Qt6::Network Qt6::Concurrent)
if(WIN32)
    target_link_libraries(Hoshi PRIVATE version pdh netapi32 shell32 ole32 rstrtmgr)
endif()

# Navigation manette : XInput sous Windows (chargé dynamiquement), SDL2 ailleurs si présent.
if(NOT WIN32)
    find_package(SDL2 QUIET)
    if(SDL2_FOUND)
        target_compile_definitions(Hoshi PRIVATE HOSHI_HAVE_SDL2)
        if(TARGET SDL2::SDL2)
            target_link_libraries(Hoshi PRIVATE SDL2::SDL2)
        else()
            target_include_directories(Hoshi PRIVATE ${SDL2_INCLUDE_DIRS})
            target_link_libraries(Hoshi PRIVATE ${SDL2_LIBRARIES})
        endif()
        message(STATUS "Hoshi : manette via SDL2")
    endif()
endif()

if(MINGW)
    # Exécutable autonome : runtime C++ lié statiquement.
    target_link_options(Hoshi PRIVATE -static -static-libgcc -static-libstdc++)
endif()

if(MSVC)
    target_compile_options(Hoshi PRIVATE /utf-8 /W3)
else()
    target_compile_options(Hoshi PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

set_target_properties(Hoshi PROPERTIES OUTPUT_NAME "Hoshi")

# Tests de détection (exécutable console, sans interface).
option(HOSHI_BUILD_TESTS "Construire les tests de détection" OFF)
if(HOSHI_BUILD_TESTS)
    qt_add_executable(hoshi_detect_test
        tests/detect_test.cpp
        src/core/Paths.cpp src/core/Lang.cpp src/core/Registry.cpp src/core/Settings.cpp src/core/RomDetector.cpp
        src/core/Library.cpp src/core/CoverManager.cpp src/core/Net.cpp src/core/Launcher.cpp src/core/CoopKit.cpp
        src/core/Emulators.cpp src/core/Archive.cpp src/core/Tools.cpp src/core/Saves.cpp src/core/Organizer.cpp
        src/core/GameBoost.cpp src/core/HardwareInfo.cpp src/core/FpsMonitor.cpp src/core/PcChecker.cpp
        resources/hoshi.qrc)
    target_link_libraries(hoshi_detect_test PRIVATE Qt6::Core Qt6::CorePrivate Qt6::Gui Qt6::GuiPrivate Qt6::Network Qt6::Concurrent)
    if(WIN32)
        target_link_libraries(hoshi_detect_test PRIVATE version pdh netapi32 shell32 ole32 rstrtmgr)
    endif()
    if(MINGW)
        target_link_options(hoshi_detect_test PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    target_include_directories(hoshi_detect_test PRIVATE src)
endif()

install(TARGETS Hoshi RUNTIME DESTINATION . BUNDLE DESTINATION .)
