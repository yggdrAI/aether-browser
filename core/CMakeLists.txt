# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
qt_add_library(aether_core STATIC
    storage/Database.cpp storage/Database.h
    storage/Settings.cpp storage/Settings.h
    browser/AddressResolver.cpp browser/AddressResolver.h
    browser/Suggestions.cpp browser/Suggestions.h
    browser/BrowserWindow.cpp browser/BrowserWindow.h
    browser/Library.cpp browser/Library.h
    browser/Importer.cpp browser/Importer.h
    browser/Assistant.cpp browser/Assistant.h
    browser/Profiles.cpp browser/Profiles.h
    browser/Shortcuts.cpp browser/Shortcuts.h
    browser/TabModel.cpp browser/TabModel.h
    browser/Workspaces.cpp browser/Workspaces.h
    downloads/Downloads.cpp downloads/Downloads.h
    platform/Updates.cpp platform/Updates.h
    platform/Desktop.cpp platform/Desktop.h
    platform/Vault.cpp platform/Vault.h
    platform/Graphics.cpp platform/Graphics.h
    platform/Network.cpp platform/Network.h
    performance/ResourceMonitor.cpp performance/ResourceMonitor.h
    performance/SuspensionPolicy.cpp performance/SuspensionPolicy.h
    privacy/Fingerprint.cpp privacy/Fingerprint.h
    privacy/FilterEngine.cpp privacy/FilterEngine.h
    privacy/FilterLists.cpp privacy/FilterLists.h
    privacy/Permissions.cpp privacy/Permissions.h
    privacy/RequestInterceptor.cpp privacy/RequestInterceptor.h
    privacy/Shield.cpp privacy/Shield.h
    privacy/SiteRules.cpp privacy/SiteRules.h
)
target_include_directories(aether_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(aether_core
    PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Sql Qt6::WebEngineCore Qt6::WebEngineQuick
    PRIVATE Qt6::Concurrent aether::filter)
if(TARGET Qt6::DBus)
    target_link_libraries(aether_core PRIVATE Qt6::DBus)
    target_compile_definitions(aether_core PRIVATE AETHER_HAS_DBUS)
endif()

# Passwords and keys go to the desktop's own secret store. Without the library
# AETHER still works, but offers to keep none.
find_package(PkgConfig)
if(PkgConfig_FOUND)
    pkg_check_modules(SECRET IMPORTED_TARGET libsecret-1)
endif()
if(SECRET_FOUND)
    target_link_libraries(aether_core PRIVATE PkgConfig::SECRET)
    target_compile_definitions(aether_core PRIVATE AETHER_HAS_LIBSECRET)
endif()

# Updates: off unless a release address and the public key to check it are given.
# Distribution packages leave them out, because the package manager does this job.
set(AETHER_UPDATE_URL "" CACHE STRING "Address of release.json")
set(AETHER_UPDATE_KEY "" CACHE STRING "Ed25519 public key, base64, as printed by scripts/release.py keygen")
set(AETHER_UPDATE_PLATFORM "linux-x86_64-arch" CACHE STRING "Which file of a release fits this build")
find_package(OpenSSL)
if(OpenSSL_FOUND)
    target_link_libraries(aether_core PRIVATE OpenSSL::Crypto)
    target_compile_definitions(aether_core PRIVATE AETHER_HAS_OPENSSL)
    if(AETHER_UPDATE_URL AND AETHER_UPDATE_KEY)
        target_compile_definitions(aether_core PRIVATE AETHER_UPDATE_URL="${AETHER_UPDATE_URL}"
            AETHER_UPDATE_KEY="${AETHER_UPDATE_KEY}" AETHER_UPDATE_PLATFORM="${AETHER_UPDATE_PLATFORM}")
    endif()
endif()
