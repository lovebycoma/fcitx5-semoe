cmake_minimum_required(VERSION 3.21)

project(fcitx5-hangul-semoe VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

option(ENABLE_FCITX "Build the Fcitx 5 addon" ON)
option(ENABLE_TEST "Build tests" ON)

set(SEMOE_DATA_INSTALL_DIR "${CMAKE_INSTALL_FULL_DATADIR}/fcitx5-hangul-semoe"
    CACHE PATH "Where the layout data is installed")

add_subdirectory(src/core)
if (ENABLE_FCITX)
    add_subdirectory(src/fcitx)
endif()

install(FILES data/semoe.layout DESTINATION "${SEMOE_DATA_INSTALL_DIR}")

if (ENABLE_TEST)
    enable_testing()
    add_subdirectory(test)
endif()
