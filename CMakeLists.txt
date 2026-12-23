cmake_minimum_required(VERSION 3.21)

# Single source of the tool version (window title, release file names)
project(Shell_Utility VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Update information of the newest release, read by AppUpdater
set(APP_UPDATE_URL "https://github.com/GeneralEmbeddedCLibraries/shell-utility/releases/latest/download/latest.json"
    CACHE STRING "Address of latest.json")

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets SerialPort Network PrintSupport)

add_subdirectory(third_party/qcustomplot)

set(APP_SOURCES
    src/main.cpp
    src/MainWindow.h src/MainWindow.cpp src/MainWindow.ui
    src/GuiCommon.h src/GuiCommon.cpp

    src/comm/AppUpdater.h src/comm/AppUpdater.cpp
    src/comm/Cli.h src/comm/Cli.cpp
    src/comm/SerialWorker.h src/comm/SerialWorker.cpp

    src/core/AppSettings.h src/core/AppSettings.cpp
    src/core/Common.h src/core/Common.cpp
    src/core/DeviceInterface.h src/core/DeviceInterface.cpp
    src/core/Parameter.h src/core/Parameter.cpp
    src/core/ParameterGroupes.h src/core/ParameterGroupes.cpp
    src/core/StreamHistory.h src/core/StreamHistory.cpp
    src/core/StreamRecorder.h src/core/StreamRecorder.cpp

    src/menus/AboutMenu.h src/menus/AboutMenu.cpp src/menus/AboutMenu.ui
    src/menus/CliConsole.h src/menus/CliConsole.cpp
    src/menus/CliMenu.h src/menus/CliMenu.cpp src/menus/CliMenu.ui
    src/menus/ComMenu.h src/menus/ComMenu.cpp src/menus/ComMenu.ui
    src/menus/ControlMenu.h src/menus/ControlMenu.cpp
    src/menus/NavigationButton.h src/menus/NavigationButton.cpp
    src/menus/ParMenu.h src/menus/ParMenu.cpp src/menus/ParMenu.ui
    src/menus/ParTreeView.h src/menus/ParTreeView.cpp
    src/menus/PlotMenu.h src/menus/PlotMenu.cpp src/menus/PlotMenu.ui
    src/menus/PlotSettings.h src/menus/PlotSettings.cpp src/menus/PlotSettings.ui
    src/menus/PopOutWindow.h src/menus/PopOutWindow.cpp
    src/menus/RemovableRow.h src/menus/RemovableRow.cpp
    src/menus/ResponsiveBox.h src/menus/ResponsiveBox.cpp
    src/menus/SettingsMenu.h src/menus/SettingsMenu.cpp
    src/menus/SettingsPopup.h src/menus/SettingsPopup.cpp
    src/menus/ToggleSwitch.h src/menus/ToggleSwitch.cpp

    resources/resources.qrc
)

if(WIN32)
    # Exe icon and version info
    set(APP_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
    configure_file(resources/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    list(APPEND APP_SOURCES ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
endif()

qt_add_executable(Shell_Utility WIN32 ${APP_SOURCES})

target_include_directories(Shell_Utility PRIVATE src)

target_compile_definitions(Shell_Utility PRIVATE
    APP_VERSION="${PROJECT_VERSION}"
    APP_UPDATE_URL="${APP_UPDATE_URL}"
)

target_link_libraries(Shell_Utility PRIVATE
    Qt6::Widgets
    Qt6::SerialPort
    Qt6::Network
    qcustomplot
)

include(GNUInstallDirs)
install(TARGETS Shell_Utility RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(WIN32)
    # Qt and MinGW runtime DLLs next to the built exe, so build/<preset>/
    # starts without the Qt and MinGW bin folders on PATH (copies only what changed)
    add_custom_command(TARGET Shell_Utility POST_BUILD
        COMMAND $<TARGET_FILE:Qt6::windeployqt> --no-translations --compiler-runtime --verbose 0
                $<TARGET_FILE:Shell_Utility>
        COMMENT "windeployqt: Qt and MinGW runtime DLLs next to Shell_Utility.exe"
    )

    # `cmake --install build/release --prefix <absolute path>/dist` produces a
    # self-contained folder that runs on machines without Qt
    qt_generate_deploy_app_script(
        TARGET Shell_Utility
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
else()
    # Menu entry and icon, also used by the AppImage (scripts/build_appimage.sh)
    install(FILES resources/linux/shell-utility.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/icons/app_icon.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME shell-utility.png)
endif()
