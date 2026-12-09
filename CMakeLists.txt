cmake_minimum_required(VERSION 3.21)
project(LanScreenSuite VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

add_library(lan_core STATIC
    common/protocol.h
    core/net_server.h
    core/net_server.cpp
    core/net_client.h
    core/net_client.cpp
    client/ip_history.h
    client/ip_history.cpp
)

target_include_directories(lan_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/client
)

target_link_libraries(lan_core PUBLIC
    Qt6::Core
    Qt6::Network
)

add_executable(loopback_test
    tests/loopback_test.cpp
)

target_include_directories(loopback_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/client
)

target_link_libraries(loopback_test PRIVATE
    lan_core
    Qt6::Core
)

set(CLIENT_SOURCES
    client/main.cpp
    client/connect_dialog.h
    client/connect_dialog.cpp
    client/stream_window.h
    client/stream_window.cpp
)

add_executable(lan_client ${CLIENT_SOURCES})

target_include_directories(lan_client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/client
)

target_link_libraries(lan_client PRIVATE
    lan_core
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

if(APPLE)
    enable_language(OBJCXX)

    find_library(COREGRAPHICS_LIB CoreGraphics REQUIRED)
    find_library(COREFOUNDATION_LIB CoreFoundation REQUIRED)
    find_library(SCREENCAPTUREKIT_LIB ScreenCaptureKit REQUIRED)
    find_library(COREMEDIA_LIB CoreMedia REQUIRED)
    find_library(COREVIDEO_LIB CoreVideo REQUIRED)
    find_library(COREIMAGE_LIB CoreImage REQUIRED)
    find_library(IMAGEIO_LIB ImageIO REQUIRED)
    find_library(APPKIT_LIB AppKit REQUIRED)

    add_executable(lan_host
        host/main.cpp
        host/host_window.h
        host/host_window.cpp
        host/window_enumerator.h
        host/window_enumerator.mm
        host/screen_capturer.h
        host/screen_capturer.mm
    )

    target_include_directories(lan_host PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/common
        ${CMAKE_CURRENT_SOURCE_DIR}/core
        ${CMAKE_CURRENT_SOURCE_DIR}/client
        ${CMAKE_CURRENT_SOURCE_DIR}/host
    )

    target_link_libraries(lan_host PRIVATE
        lan_core
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        ${COREGRAPHICS_LIB}
        ${COREFOUNDATION_LIB}
        ${SCREENCAPTUREKIT_LIB}
        ${COREMEDIA_LIB}
        ${COREVIDEO_LIB}
        ${COREIMAGE_LIB}
        ${IMAGEIO_LIB}
        ${APPKIT_LIB}
    )

    set_target_properties(lan_client PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.lanscreensuite.client"
    )
    set_target_properties(lan_host PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.lanscreensuite.host"
    )
endif()
