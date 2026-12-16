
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

add_executable(
    queue_test
    queue_test.cc
)
target_include_directories(
    queue_test
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
)
target_link_libraries(
    queue_test
    gtest_main
    $<TARGET_OBJECTS:otter-dtype>
)

add_executable(
    stack_test
    stack_test.cc
)
target_include_directories(
    stack_test
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
)
target_link_libraries(
    stack_test
    gtest_main
    $<TARGET_OBJECTS:otter-dtype>
)

add_executable(
    string_registry_test
    string_value_registry_test.cpp
)
target_include_directories(
    string_registry_test
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
)
target_link_libraries(
    string_registry_test
    gtest_main
    $<TARGET_OBJECTS:otter-dtype>
)

add_executable(
    task_context_test
    task_context_test.cpp
    "${PROJECT_SOURCE_DIR}/src/otter-task-graph/task-context.c"
)
target_include_directories(
    task_context_test
    PRIVATE
    "${PROJECT_SOURCE_DIR}/src/otter-task-graph"
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
)
target_link_libraries(
    task_context_test
    gtest_main
    Otter::debug_level
)

add_executable(
    task_manager_test
    task_manager_test.cpp
    "${PROJECT_SOURCE_DIR}/src/otter-task-graph/task-manager.cpp"
)
target_include_directories(
    task_manager_test
    PRIVATE
    "${PROJECT_SOURCE_DIR}/src/otter-task-graph"
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
)
target_link_libraries(
    task_manager_test
    gtest_main
    Otter::debug_level
    pthread
)

include(GoogleTest)
gtest_discover_tests(queue_test)
gtest_discover_tests(stack_test)
gtest_discover_tests(string_registry_test)
gtest_discover_tests(task_context_test)
gtest_discover_tests(task_manager_test)

add_executable(
    trace_task_graph_test_event_attributes
    trace_task_graph_test_event_attributes.cpp
)
target_include_directories(
    trace_task_graph_test_event_attributes
    PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
    "${PROJECT_SOURCE_DIR}"
)
target_link_libraries(
    trace_task_graph_test_event_attributes
    gtest_main
    otter-trace
    $<TARGET_OBJECTS:otter-dtype>
    OTF2::otf2
    pthread
)
gtest_discover_tests(trace_task_graph_test_event_attributes)

add_executable(
    trace_region_test
    trace_region_test.cpp
)
target_include_directories(
    trace_region_test
    PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
    "${PROJECT_SOURCE_DIR}"
)
target_link_libraries(
    trace_region_test
    gtest_main
    otter-trace
    $<TARGET_OBJECTS:otter-dtype>
    OTF2::otf2
    pthread
)
gtest_discover_tests(trace_region_test)

add_executable(
    otter_task_graph_e2e_test
    otter_task_graph_e2e_test.cpp
)
target_include_directories(
    otter_task_graph_e2e_test
    PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
    "${PROJECT_SOURCE_DIR}"
)
target_link_libraries(
    otter_task_graph_e2e_test
    gtest_main
    otter-task-graph
    OTF2::otf2
    pthread
)
gtest_discover_tests(otter_task_graph_e2e_test)

add_executable(
    otter_region_e2e_test
    otter_region_e2e_test.cpp
)
target_include_directories(
    otter_region_e2e_test
    PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/include"
    "${PROJECT_SOURCE_DIR}"
)
target_link_libraries(
    otter_region_e2e_test
    gtest_main
    otter-task-graph
    OTF2::otf2
    pthread
)
gtest_discover_tests(otter_region_e2e_test)
