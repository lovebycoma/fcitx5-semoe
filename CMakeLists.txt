cmake_minimum_required(VERSION 3.21)

project(fcitx5-hangul-semoe VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

option(ENABLE_FCITX "Build the Fcitx 5 addon" ON)
option(ENABLE_TEST "Build tests" ON)
option(ENABLE_FCITX_TEST "Build the Fcitx integration test (needs the TestFrontend module)" ON)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(SemoeRust)

if (ENABLE_FCITX)
    add_subdirectory(src/fcitx)
endif()

if (ENABLE_TEST)
    enable_testing()
    add_subdirectory(test)
endif()
