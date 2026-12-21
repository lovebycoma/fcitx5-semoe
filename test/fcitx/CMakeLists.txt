find_package(Fcitx5Module REQUIRED COMPONENTS TestFrontend TestIM)

# Lay out addon metadata and data the way Fcitx looks them up, under
# ${CMAKE_CURRENT_BINARY_DIR}; the addon library itself is in ${PROJECT_BINARY_DIR}/bin.
set(_stage "${CMAKE_CURRENT_BINARY_DIR}/data")
add_custom_target(semoe-test-data ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${_stage}/addon" "${_stage}/inputmethod" "${_stage}/semoe"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROJECT_BINARY_DIR}/src/fcitx/semoe-addon.conf" "${_stage}/addon/semoe.conf"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROJECT_SOURCE_DIR}/src/fcitx/semoe-im.conf" "${_stage}/inputmethod/semoe.conf"
    COMMAND ${CMAKE_COMMAND} -E copy "${PROJECT_SOURCE_DIR}/data/semoe.layout" "${_stage}/semoe/semoe.layout"
    VERBATIM)

add_executable(test-fcitx test_fcitx.cpp)
target_link_libraries(test-fcitx PRIVATE Fcitx5::Core Fcitx5::Module::TestFrontend)
target_compile_definitions(test-fcitx PRIVATE
    TESTING_BINARY_DIR="${PROJECT_BINARY_DIR}"
    TESTING_DATA_DIR="${_stage}")
add_dependencies(test-fcitx semoe semoe-test-data)
add_test(NAME fcitx COMMAND test-fcitx)
