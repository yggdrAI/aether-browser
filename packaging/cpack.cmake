# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
# Packages:  cpack --config build/CPackConfig.cmake -G DEB | RPM | NSIS | ZIP | DragNDrop
# DEB and RPM use the Qt of the distribution, so build them on the distribution they are for.
set(CPACK_PACKAGE_NAME aether-browser)
set(CPACK_PACKAGE_VENDOR "AETHER contributors")
set(CPACK_PACKAGE_CONTACT "AETHER contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Web browser with built-in filtering, workspaces and sleeping tabs")
set(CPACK_RESOURCE_FILE_LICENSE ${PROJECT_SOURCE_DIR}/LICENSE)
set(CPACK_PACKAGE_INSTALL_DIRECTORY AETHER)
set(CPACK_PACKAGE_EXECUTABLES aether AETHER)
set(CPACK_STRIP_FILES ON)
set(CPACK_VERBATIM_VARIABLES ON)

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION web)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# What is only named in QML; the libraries are found by dpkg-shlibdeps.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-effects, qml6-module-qtquick-shapes, qml6-module-qtquick-dialogs, qml6-module-qtquick-window, qml6-module-qtqml-workerscript, qml6-module-qtwebengine, libqt6sql6-sqlite, qt6-svg-plugins, xdg-utils, hicolor-icon-theme")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, xdg-desktop-portal, fonts-inter")

set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "Apache-2.0 AND MPL-2.0 AND MIT AND ISC AND Unicode-3.0")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Internet")
set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtdeclarative, qt6-qtwebengine, qt6-qtsvg, qt6-qtwayland, xdg-utils, hicolor-icon-theme")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/share/applications /usr/share/metainfo /usr/share/icons
    /usr/share/icons/hicolor /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps /usr/share/licenses)

if(WIN32 OR APPLE)
    # Qt comes along here, as separate libraries that can be replaced.
    qt_generate_deploy_qml_app_script(TARGET aether OUTPUT_SCRIPT deploy_script NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${deploy_script})
endif()

if(WIN32)
    set(CPACK_GENERATOR "NSIS;ZIP")
    set(CPACK_NSIS_DISPLAY_NAME AETHER)
    set(CPACK_NSIS_PACKAGE_NAME AETHER)
    set(CPACK_NSIS_MUI_ICON ${PROJECT_SOURCE_DIR}/packaging/windows/aether.ico)
    set(CPACK_NSIS_MUI_UNIICON ${PROJECT_SOURCE_DIR}/packaging/windows/aether.ico)
    set(CPACK_NSIS_INSTALLED_ICON_NAME bin\\aether.exe)
    # An update removes the old program first. Profiles lie elsewhere and stay.
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_EXECUTABLES_DIRECTORY bin)
    # Makes AETHER appear among the browsers in Windows' settings.
    file(READ ${PROJECT_SOURCE_DIR}/packaging/windows/register.nsh CPACK_NSIS_EXTRA_INSTALL_COMMANDS)
    file(READ ${PROJECT_SOURCE_DIR}/packaging/windows/unregister.nsh CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS)
elseif(APPLE)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_DMG_VOLUME_NAME AETHER)
endif()
include(CPack)
