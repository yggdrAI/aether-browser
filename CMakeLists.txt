# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.25)
project(aether-browser VERSION 0.3.0 LANGUAGES C CXX
        DESCRIPTION "Privacy-first web browser for Linux")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(AETHER_TESTS "Build the tests" ON)

find_package(Qt6 6.10 REQUIRED COMPONENTS ShaderTools
    Concurrent Core DBus Gui Network Qml Quick QuickControls2 Sql Svg WebEngineCore WebEngineQuick)
qt_standard_project_setup(REQUIRES 6.10)

add_compile_options(-Wall -Wextra)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # The folder of the build does not end up in the program.
    add_compile_options(-ffile-prefix-map=${CMAKE_SOURCE_DIR}=. -ffile-prefix-map=${CMAKE_BINARY_DIR}=build)
    add_compile_options(-fstack-protector-strong -fstack-clash-protection $<$<CONFIG:Release>:-D_FORTIFY_SOURCE=3>)
    add_link_options(LINKER:-z,relro,-z,now)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_definitions(AETHER_VERSION="${PROJECT_VERSION}" QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)

include(GNUInstallDirs)
if(AETHER_TESTS)
    enable_testing()
endif()
add_subdirectory(filtering)
add_subdirectory(core)
add_subdirectory(ui)
add_subdirectory(app)
if(AETHER_TESTS)
    add_subdirectory(tests)
endif()

# The licences ask to be passed on with the program.
install(FILES LICENSE THIRD_PARTY_NOTICES.txt sbom.spdx.json DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/aether-browser)
install(FILES packaging/aether-browser.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES packaging/aether-browser.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES resources/aether-browser.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
