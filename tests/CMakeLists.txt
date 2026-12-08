add_executable(phoenix_tests
    TestHarness.cpp
    test_core.cpp
    test_ecs.cpp
    test_json.cpp
    test_math.cpp
    test_scene.cpp
)

target_link_libraries(phoenix_tests PRIVATE phoenix)
target_include_directories(phoenix_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_test(NAME phoenix_tests COMMAND phoenix_tests)
