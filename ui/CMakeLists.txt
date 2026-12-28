# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
file(GLOB_RECURSE qml RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS *.qml)
set_source_files_properties(themes/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
# Every label of the settings pages, for the search. Made from the pages themselves.
file(GLOB pages CONFIGURE_DEPENDS settings/*Settings.qml)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${pages})
set(entries "")
foreach(page ${pages})
    get_filename_component(name ${page} NAME_WE)
    file(READ ${page} text)
    string(REGEX MATCHALL "(label|title): qsTr\\(\"[^\"%]+\"\\)" labels "${text}")
    foreach(label ${labels})
        string(REGEX REPLACE "^(label|title): " "" label "${label}")
        string(APPEND entries "        { file: \"${name}\", label: ${label} },\n")
    endforeach()
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/SettingsIndex.qml CONTENT "pragma Singleton\nimport QtQuick\n\nQtObject {\n    readonly property var entries: [\n@entries@    ]\n}\n" @ONLY)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/SettingsIndex.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE QT_RESOURCE_ALIAS SettingsIndex.qml)
qt_add_qml_module(aether_ui
    STATIC
    URI Aether.UI
    VERSION 1.0
    QML_FILES ${qml} ${CMAKE_CURRENT_BINARY_DIR}/SettingsIndex.qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Aether/UI
    RESOURCE_PREFIX /qt/qml)
target_link_libraries(aether_ui PUBLIC Qt6::Quick)
