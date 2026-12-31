# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
# Everything but main(), so that the integration tests can start the real thing.
qt_add_library(aether_app STATIC
    App.cpp App.h
    BackdropProvider.cpp BackdropProvider.h
    CornerCutter.cpp CornerCutter.h
    IconProvider.cpp IconProvider.h
    Notifier.cpp Notifier.h
    SingleInstance.cpp SingleInstance.h
)
target_include_directories(aether_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(aether_app
    PUBLIC aether_core aether_ui Qt6::Quick
    PRIVATE Qt6::Svg)
if(TARGET Qt6::DBus)
    target_link_libraries(aether_app PRIVATE Qt6::DBus)
    target_compile_definitions(aether_app PRIVATE AETHER_HAS_DBUS)
endif()
qt_add_shaders(aether_app shaders BATCHABLE PREFIX / FILES shaders/corner.vert shaders/corner.frag)
qt_add_shaders(aether_app frost PREFIX / GLSL "300 es,150" FILES shaders/frost.frag)

qt_add_executable(aether main.cpp)
file(GLOB icons RELATIVE ${PROJECT_SOURCE_DIR}/resources CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/icons/*.svg)
list(TRANSFORM icons PREPEND ${PROJECT_SOURCE_DIR}/resources/)
qt_add_resources(aether_app icons PREFIX / BASE ${PROJECT_SOURCE_DIR}/resources
    FILES ${icons} ${PROJECT_SOURCE_DIR}/resources/aether-browser.svg ${PROJECT_SOURCE_DIR}/resources/grain.png)
set(scripts ${PROJECT_SOURCE_DIR}/resources/scripts/login.js ${PROJECT_SOURCE_DIR}/resources/scripts/autofill.js ${PROJECT_SOURCE_DIR}/resources/scripts/reader.js ${PROJECT_SOURCE_DIR}/resources/scripts/sites.js ${PROJECT_SOURCE_DIR}/resources/scripts/media.js ${PROJECT_SOURCE_DIR}/resources/scripts/picker.js ${PROJECT_SOURCE_DIR}/third_party/readability/Readability.js)
foreach(f ${scripts})
    get_filename_component(name ${f} NAME)
    set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
qt_add_resources(aether_app scripts PREFIX /scripts FILES ${scripts})
target_link_libraries(aether PRIVATE aether_app aether_uiplugin Qt6::QuickControls2)
if(WIN32)
    target_sources(aether PRIVATE ${PROJECT_SOURCE_DIR}/packaging/windows/aether.rc)
elseif(APPLE)
    set(icon ${PROJECT_SOURCE_DIR}/packaging/macos/aether.icns)
    target_sources(aether PRIVATE ${icon})
    set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(aether PROPERTIES MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in)
endif()
set_target_properties(aether PROPERTIES WIN32_EXECUTABLE ON MACOSX_BUNDLE ON)
install(TARGETS aether RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
