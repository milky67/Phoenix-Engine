add_executable(phoenix_tests
    TestHarness.cpp
    test_animation.cpp
    test_assets.cpp
    test_audio.cpp
    test_core.cpp
    test_ecs.cpp
    test_editor.cpp
    test_json.cpp
    test_math.cpp
    test_physics.cpp
    test_registry.cpp
    test_scene.cpp
    test_scripting.cpp
    test_systems.cpp
)

target_link_libraries(phoenix_tests PRIVATE phoenix)
target_include_directories(phoenix_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(phoenix_tests PRIVATE
    PHX_TEST_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")

add_test(NAME phoenix_tests COMMAND phoenix_tests)
