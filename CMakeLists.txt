cmake_minimum_required(VERSION 3.28)

project(Snail
    VERSION 0.1.0
    DESCRIPTION "Cross-platform Deezer music player with a Qt 6 frontend and Go engine"
    LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerHardening)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network WebEngineWidgets Svg)
find_package(Qt6Keychain REQUIRED)

# QtKeychain distributions export slightly different target names.
if(TARGET Qt6Keychain::Qt6Keychain)
    set(SNAIL_KEYCHAIN_TARGET Qt6Keychain::Qt6Keychain)
elseif(TARGET qt6keychain)
    set(SNAIL_KEYCHAIN_TARGET qt6keychain)
elseif(TARGET Qt6::Keychain)
    set(SNAIL_KEYCHAIN_TARGET Qt6::Keychain)
else()
    message(FATAL_ERROR "QtKeychain was found but no known CMake target is available")
endif()

qt_standard_project_setup(REQUIRES 6.4)

set(SNAIL_SOURCES
    app/main.cpp
    app/MainWindow.cpp
    app/MainWindowDialogs.cpp
    app/MainWindow.h
    app/DesignTokens.h
    app/ClassicChrome.cpp
    app/ClassicChrome.h
    app/Theme.cpp
    app/Theme.h
    app/Sidebar.cpp
    app/Sidebar.h
    app/EngineClient.cpp
    app/EngineClient.h
    app/KeychainStore.cpp
    app/KeychainStore.h
    app/LoginDialog.cpp
    app/LoginDialog.h
    app/Models.cpp
    app/Models.h
    app/RetroScrollBar.cpp
    app/RetroScrollBar.h
    app/SeekSlider.cpp
    app/SeekSlider.h
    app/SpectrumWidget.cpp
    app/SpectrumWidget.h
    app/TrackTableModel.cpp
    app/TrackTableModel.h
    resources/resources.qrc)

qt_add_executable(snail WIN32 MANUAL_FINALIZATION ${SNAIL_SOURCES})
snail_enable_hardening(snail)

target_compile_definitions(snail PRIVATE
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_STRICT_ITERATORS
    QT_DISABLE_DEPRECATED_BEFORE=0x060400)

target_link_libraries(snail PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::WebEngineWidgets
    Qt6::Svg
    ${SNAIL_KEYCHAIN_TARGET})

# ---- Go audio engine sidecar -------------------------------------------------

option(SNAIL_BUILD_ENGINE "Build the Go sidecar engine with the frontend" ON)
option(SNAIL_BUILD_TESTS "Build C++ unit tests" ON)

if(SNAIL_BUILD_ENGINE)
    find_program(GO_EXECUTABLE NAMES go REQUIRED)
    set(SNAIL_ENGINE_BIN "${CMAKE_BINARY_DIR}/bin/snail-engine${CMAKE_EXECUTABLE_SUFFIX}")
    file(GLOB_RECURSE SNAIL_ENGINE_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/*.go"
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/go.mod"
        "${CMAKE_CURRENT_SOURCE_DIR}/engine/go.sum")

    add_custom_command(
        OUTPUT "${SNAIL_ENGINE_BIN}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/bin"
        COMMAND "${CMAKE_COMMAND}" -E env CGO_ENABLED=1 "${GO_EXECUTABLE}" build
                -trimpath -o "${SNAIL_ENGINE_BIN}" ./cmd/snail-engine
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/engine"
        DEPENDS ${SNAIL_ENGINE_SOURCES}
        COMMENT "Building Go audio engine (snail-engine)"
        VERBATIM)
    add_custom_target(snail_engine ALL DEPENDS "${SNAIL_ENGINE_BIN}")
    add_dependencies(snail snail_engine)
endif()

if(SNAIL_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.4 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        qt_add_executable(snail_tests tests/test_models.cpp app/Models.cpp app/Models.h app/TrackTableModel.cpp app/TrackTableModel.h)
        snail_enable_hardening(snail_tests)
        target_include_directories(snail_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/app")
        target_compile_definitions(snail_tests PRIVATE QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)
        target_link_libraries(snail_tests PRIVATE Qt6::Test Qt6::Core Qt6::Gui)
        add_test(NAME snail_tests COMMAND snail_tests)
    endif()
endif()

install(TARGETS snail RUNTIME DESTINATION .)
if(SNAIL_BUILD_ENGINE)
    install(PROGRAMS "${SNAIL_ENGINE_BIN}" DESTINATION .)
endif()

qt_finalize_executable(snail)
