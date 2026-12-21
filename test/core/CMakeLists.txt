foreach(name jamo layout engine)
    add_executable(test-${name} test_${name}.cpp)
    target_link_libraries(test-${name} PRIVATE semoe-core)
    target_compile_definitions(test-${name} PRIVATE
        SEMOE_TEST_LAYOUT="${PROJECT_SOURCE_DIR}/data/semoe.layout")
    add_test(NAME ${name} COMMAND test-${name})
endforeach()
