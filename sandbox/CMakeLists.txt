add_executable(phoenix_sandbox main.cpp)

target_link_libraries(phoenix_sandbox PRIVATE phoenix)
target_include_directories(phoenix_sandbox PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(PHX_HAVE_VULKAN)
    target_compile_definitions(phoenix_sandbox PRIVATE PHX_HAS_VULKAN=1)
endif()
if(STB_INCLUDE_DIR)
    target_include_directories(phoenix_sandbox PRIVATE ${STB_INCLUDE_DIR})
    target_compile_definitions(phoenix_sandbox PRIVATE PHX_HAS_STB_IMAGE_WRITE=1)
endif()
