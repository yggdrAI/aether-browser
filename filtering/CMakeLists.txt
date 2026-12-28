# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
# Builds the Rust engine with cargo and offers it as aether::filter.
find_program(CARGO cargo REQUIRED)
find_package(Threads REQUIRED)

set(crate ${CMAKE_CURRENT_SOURCE_DIR}/rust-engine)
set(target_dir ${CMAKE_CURRENT_BINARY_DIR}/cargo)
set(library ${target_dir}/release/${CMAKE_STATIC_LIBRARY_PREFIX}aether_filter${CMAKE_STATIC_LIBRARY_SUFFIX})

# Without this the program would contain the home folder of whoever built it.
if(DEFINED ENV{CARGO_HOME})
    set(cargo_home $ENV{CARGO_HOME})
elseif(WIN32)
    set(cargo_home $ENV{USERPROFILE}/.cargo)
else()
    set(cargo_home $ENV{HOME}/.cargo)
endif()
string(ASCII 31 separator)
string(REPLACE " " "${separator}" flags "$ENV{RUSTFLAGS}")
list(APPEND flags --remap-path-prefix=${cargo_home}=cargo --remap-path-prefix=${crate}=filter)
list(JOIN flags "${separator}" flags)

add_custom_command(
    OUTPUT ${library}
    COMMAND ${CMAKE_COMMAND} -E env --unset=RUSTFLAGS CARGO_ENCODED_RUSTFLAGS=${flags} ${CARGO} build --release --locked --manifest-path ${crate}/Cargo.toml --target-dir ${target_dir}
    DEPENDS ${crate}/Cargo.toml ${crate}/Cargo.lock ${crate}/src/lib.rs ${crate}/src/preprocess.rs ${crate}/src/scriptlets.js
    COMMENT "Building the Rust filter engine"
    USES_TERMINAL VERBATIM)
add_custom_target(aether_filter_build DEPENDS ${library})

# What Rust's own library needs from the system.
if(WIN32)
    set(system_libs ws2_32 userenv ntdll bcrypt advapi32)
else()
    set(system_libs ${CMAKE_DL_LIBS} m)
endif()
add_library(aether_filter STATIC IMPORTED GLOBAL)
set_target_properties(aether_filter PROPERTIES
    IMPORTED_LOCATION ${library}
    INTERFACE_INCLUDE_DIRECTORIES ${crate}/include
    INTERFACE_LINK_LIBRARIES "Threads::Threads;${system_libs}")
add_dependencies(aether_filter aether_filter_build)
add_library(aether::filter ALIAS aether_filter)

if(AETHER_TESTS)
    add_test(NAME rust-engine
        COMMAND ${CARGO} test --locked --manifest-path ${crate}/Cargo.toml --target-dir ${target_dir}-test)
endif()
