semoe_add_cargo_test(core)

find_package(Python3 COMPONENTS Interpreter)
if (Python3_FOUND)
    add_test(NAME converter
        COMMAND "${Python3_EXECUTABLE}" -I
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_nalgaeset2semoe.py"
                "${PROJECT_SOURCE_DIR}")
    add_test(NAME release-notes
        COMMAND "${Python3_EXECUTABLE}" -I
                "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_release_notes.py"
                "${PROJECT_SOURCE_DIR}")
endif()

if (ENABLE_FCITX AND ENABLE_FCITX_TEST)
    add_subdirectory(fcitx)
endif()
