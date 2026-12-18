# # # GoogleTest Framework # # # # # # # # # # # # # # # # # # # # # # # # #

message(STATUS "Unit tests enabled")

# GoogleTest requires at least C++11
set(CMAKE_CXX_STANDARD 11)

include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/GoogleTest.git
  GIT_TAG 52eb8108c5bdec04579160ae17225d66034bd723 # 1.17.0
)

FetchContent_GetProperties(googletest)
if(NOT googletest_POPULATED)
  FetchContent_MakeAvailable(googletest)
endif()

enable_testing()
include(GoogleTest)

function(add_otter_unit_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDES;LIBS" ${ARGN})
    add_executable(${name} ${ARG_SOURCES})
    target_include_directories(${name} PRIVATE ${ARG_INCLUDES})
    target_link_libraries(${name} PRIVATE gtest_main ${ARG_LIBS})
    gtest_discover_tests(${name})
endfunction()

set(_dtype_includes
    "${PROJECT_SOURCE_DIR}/include"
)
set(_dtype_libs
    $<TARGET_OBJECTS:otter-dtype>
)

set(_task_graph_internal_includes
    "${PROJECT_SOURCE_DIR}/src/otter-task-graph"
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
)

set(_trace_and_e2e_includes
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
    "${PROJECT_SOURCE_DIR}"
)
set(_trace_libs
    otter-trace
    $<TARGET_OBJECTS:otter-dtype>
    OTF2::otf2
    pthread
)
set(_task_graph_e2e_libs
    otter-task-graph
    OTF2::otf2
    pthread
)

# otter-dtype tests
add_otter_unit_test(queue_test
    SOURCES queue_test.cc
    INCLUDES ${_dtype_includes}
    LIBS ${_dtype_libs}
)
add_otter_unit_test(stack_test
    SOURCES stack_test.cc
    INCLUDES ${_dtype_includes}
    LIBS ${_dtype_libs}
)
add_otter_unit_test(string_registry_test
    SOURCES string_value_registry_test.cpp
    INCLUDES ${_dtype_includes}
    LIBS ${_dtype_libs}
)

# otter-task-graph internal component tests
add_otter_unit_test(task_context_test
    SOURCES
        task_context_test.cpp
        "${PROJECT_SOURCE_DIR}/src/otter-task-graph/task-context.c"
    INCLUDES ${_task_graph_internal_includes}
    LIBS Otter::debug_level
)
add_otter_unit_test(task_manager_test
    SOURCES
        task_manager_test.cpp
        "${PROJECT_SOURCE_DIR}/src/otter-task-graph/task-manager.cpp"
    INCLUDES ${_task_graph_internal_includes}
    LIBS Otter::debug_level pthread
)

# otter-trace tests
add_otter_unit_test(trace_task_graph_test_event_attributes
    SOURCES trace_task_graph_test_event_attributes.cpp
    INCLUDES ${_trace_and_e2e_includes}
    LIBS ${_trace_libs}
)
add_otter_unit_test(trace_region_test
    SOURCES trace_region_test.cpp
    INCLUDES ${_trace_and_e2e_includes}
    LIBS ${_trace_libs}
)

# otter-task-graph E2E tests
add_otter_unit_test(otter_task_graph_e2e_test
    SOURCES otter_task_graph_e2e_test.cpp
    INCLUDES ${_trace_and_e2e_includes}
    LIBS ${_task_graph_e2e_libs}
)
add_otter_unit_test(otter_region_e2e_test
    SOURCES otter_region_e2e_test.cpp
    INCLUDES ${_trace_and_e2e_includes}
    LIBS ${_task_graph_e2e_libs}
)
add_otter_unit_test(otter_region_e2e_test_macros_region_start_end
    SOURCES otter_region_e2e_test_macros_region_start_end.cpp
    INCLUDES ${_trace_and_e2e_includes}
    LIBS ${_task_graph_e2e_libs}
)
add_otter_unit_test(otter_region_e2e_test_macros_c
    SOURCES
        otter_region_e2e_test_macros_c.cpp
        otter_region_e2e_test_macros_c_tu.c
    INCLUDES ${_trace_and_e2e_includes}
    LIBS ${_task_graph_e2e_libs}
)
