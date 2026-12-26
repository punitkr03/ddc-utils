cmake_minimum_required(VERSION 3.16)
project(hdmi_ddc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BUILD_TESTING "Build unit tests" ON)
option(BUILD_TRAY "Build Qt 6 system tray GUI when Qt6 Widgets is available" ON)

add_library(ddc_core STATIC
    src/ddc/protocol.cpp
    src/ddc/discovery.cpp
    src/ddc/transport.cpp
    src/ddc/capabilities.cpp
)
target_include_directories(ddc_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(ddc_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(hdmi-ddc
    src/cli/args.cpp
    src/cli/commands.cpp
    src/cli/main.cpp
)
target_link_libraries(hdmi-ddc PRIVATE ddc_core)
target_compile_options(hdmi-ddc PRIVATE -Wall -Wextra -Wpedantic)

install(TARGETS hdmi-ddc RUNTIME DESTINATION bin)

if(BUILD_TRAY)
    find_package(Qt6 QUIET COMPONENTS Widgets)
    if(Qt6_FOUND)
        set(CMAKE_AUTOMOC ON)
        set(CMAKE_AUTORCC ON)
        add_executable(hdmi-ddc-tray
            src/tray/worker.cpp
            src/tray/popup.cpp
            src/tray/info_window.cpp
            src/tray/main.cpp
            resources/resources.qrc
        )
        target_link_libraries(hdmi-ddc-tray PRIVATE ddc_core Qt6::Widgets)
        target_compile_options(hdmi-ddc-tray PRIVATE -Wall -Wextra -Wpedantic)
        install(TARGETS hdmi-ddc-tray RUNTIME DESTINATION bin)
        install(FILES resources/hdmi-ddc.svg DESTINATION share/icons/hicolor/scalable/apps)
    else()
        message(STATUS "Qt6::Widgets not found; skipping hdmi-ddc-tray (install qt6-qtbase-devel on Fedora or qt6-base-dev on Debian/Ubuntu).")
    endif()
endif()

if(BUILD_TESTING)
    enable_testing()
    add_executable(test_ddc tests/test_ddc.cpp)
    target_link_libraries(test_ddc PRIVATE ddc_core)
    target_compile_options(test_ddc PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME test_ddc COMMAND test_ddc)
endif()
