cmake_minimum_required(VERSION 3.21)

project(kremote
    VERSION 0.1.0
    DESCRIPTION "Remote control client for wfview / Icom radios"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    Network
    Multimedia
)

qt_standard_project_setup()

qt_add_executable(kremote
    main.cpp
    src/wfviewclient.cpp
    src/audiohandler.cpp
)

qt_add_qml_module(kremote
    URI KRemote
    VERSION 1.0
    QML_FILES
        qml/Main.qml
)

target_include_directories(kremote PRIVATE src)

target_link_libraries(kremote
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Network
        Qt6::Multimedia
)

if(ANDROID)
    set_target_properties(kremote PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_MIN_SDK_VERSION    26
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_ABIS               "arm64-v8a;armeabi-v7a"
    )
endif()
