add_library(semoe-core STATIC
    engine.cpp
    jamo.cpp
    layout.cpp
)
target_include_directories(semoe-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(semoe-core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(semoe-core PRIVATE -Wall -Wextra -Wpedantic)
endif()
