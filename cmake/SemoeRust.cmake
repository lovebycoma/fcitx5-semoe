# SPDX-License-Identifier: MIT
#
# Builds the Rust core (crates/) with cargo and exposes it as the imported
# static library target semoe::core, together with its C header.

find_program(CARGO_EXECUTABLE cargo REQUIRED)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(SEMOE_CARGO_PROFILE dev)
    set(SEMOE_CARGO_PROFILE_DIR debug)
else()
    set(SEMOE_CARGO_PROFILE release)
    set(SEMOE_CARGO_PROFILE_DIR release)
endif()

set(SEMOE_CARGO_TARGET_DIR "${PROJECT_BINARY_DIR}/cargo")
set(SEMOE_CORE_LIBRARY
    "${SEMOE_CARGO_TARGET_DIR}/${SEMOE_CARGO_PROFILE_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}semoe_fcitx${CMAKE_STATIC_LIBRARY_SUFFIX}")

# The workspace has no dependencies, so the build never needs the network.
# A private CARGO_HOME keeps package builds away from an unwritable $HOME.
if (DEFINED ENV{CARGO_HOME})
    set(SEMOE_CARGO_HOME "$ENV{CARGO_HOME}")
else()
    set(SEMOE_CARGO_HOME "${PROJECT_BINARY_DIR}/cargo-home")
endif()
set(SEMOE_CARGO_ENV
    "CARGO_HOME=${SEMOE_CARGO_HOME}"
    "CARGO_TARGET_DIR=${SEMOE_CARGO_TARGET_DIR}")
set(SEMOE_CARGO_FLAGS --offline --locked --profile ${SEMOE_CARGO_PROFILE})

file(GLOB_RECURSE SEMOE_RUST_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/crates/*.rs"
    "${PROJECT_SOURCE_DIR}/crates/*.toml"
    "${PROJECT_SOURCE_DIR}/crates/*.h")

add_custom_command(
    OUTPUT "${SEMOE_CORE_LIBRARY}"
    COMMAND ${CMAKE_COMMAND} -E env ${SEMOE_CARGO_ENV}
            "${CARGO_EXECUTABLE}" build ${SEMOE_CARGO_FLAGS} -p semoe-fcitx
    DEPENDS ${SEMOE_RUST_SOURCES}
            "${PROJECT_SOURCE_DIR}/Cargo.toml"
            "${PROJECT_SOURCE_DIR}/Cargo.lock"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Building the Rust core with cargo"
    USES_TERMINAL
    VERBATIM)
add_custom_target(semoe-core-cargo DEPENDS "${SEMOE_CORE_LIBRARY}")

find_package(Threads REQUIRED)
add_library(semoe-core STATIC IMPORTED GLOBAL)
add_dependencies(semoe-core semoe-core-cargo)
set_target_properties(semoe-core PROPERTIES
    IMPORTED_LOCATION "${SEMOE_CORE_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/crates/semoe-fcitx/include"
    INTERFACE_LINK_LIBRARIES "Threads::Threads;${CMAKE_DL_LIBS};m")
# Keep the Rust standard library's symbols out of the addon's exports.
target_link_options(semoe-core INTERFACE "LINKER:--exclude-libs,ALL")

# Runs the Rust unit tests; used by test/CMakeLists.txt.
function(semoe_add_cargo_test name)
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND} -E env ${SEMOE_CARGO_ENV}
                "${CARGO_EXECUTABLE}" test ${SEMOE_CARGO_FLAGS} --workspace
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endfunction()
