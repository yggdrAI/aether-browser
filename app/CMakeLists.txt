# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
# Everything but main(), so that the integration tests can start the real thing.
qt_add_library(aether_app STATIC
    App.cpp App.h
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
endif()
qt_add_shaders(aether_app shaders PREFIX / FILES shaders/corner.vert shaders/corner.frag)

qt_add_executable(aether main.cpp)
file(GLOB icons RELATIVE ${PROJECT_SOURCE_DIR}/resources CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/resources/icons/*.svg)
list(TRANSFORM icons PREPEND ${PROJECT_SOURCE_DIR}/resources/)
qt_add_resources(aether_app icons PREFIX / BASE ${PROJECT_SOURCE_DIR}/resources
    FILES ${icons} ${PROJECT_SOURCE_DIR}/resources/aether-browser.svg ${PROJECT_SOURCE_DIR}/resources/grain.png)
set(scripts ${PROJECT_SOURCE_DIR}/resources/scripts/login.js ${PROJECT_SOURCE_DIR}/resources/scripts/autofill.js ${PROJECT_SOURCE_DIR}/resources/scripts/reader.js ${PROJECT_SOURCE_DIR}/third_party/readability/Readability.js)
foreach(f ${scripts})
    get_filename_component(name ${f} NAME)
    set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
qt_add_resources(aether_app scripts PREFIX /scripts FILES ${scripts})
target_link_libraries(aether PRIVATE aether_app aether_uiplugin Qt6::QuickControls2)
install(TARGETS aether RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
