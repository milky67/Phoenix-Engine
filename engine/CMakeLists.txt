add_library(phoenix STATIC
    src/core/FileSystem.cpp
    src/core/JobSystem.cpp
    src/core/Json.cpp
    src/core/Log.cpp
    src/core/Scheduler.cpp
    src/ecs/ECS.cpp
    src/scene/Scene.cpp
)

target_include_directories(phoenix PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(phoenix PUBLIC phoenix_warnings)
target_compile_features(phoenix PUBLIC cxx_std_20)

find_package(Threads REQUIRED)
target_link_libraries(phoenix PUBLIC Threads::Threads)
