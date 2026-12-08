# GLSL -> SPIR-V compilation embedded into the binary.
#
# Shaders are compiled at build time with glslangValidator and converted by
# scripts/embed_spirv.py into C++ headers exposing:
#     phx::shaders::<name>()  -> std::span<const uint32_t>
# This keeps shader loading identical on desktop and Android (no runtime
# filesystem dependency) and makes the shaders part of the executable.

find_program(GLSLANG_VALIDATOR NAMES glslangValidator glslang)
if(GLSLANG_VALIDATOR)
    set(PHX_HAVE_GLSLANG ON)
else()
    set(PHX_HAVE_GLSLANG OFF)
    message(STATUS "glslangValidator not found - shaders will not be compiled")
endif()

find_package(Python3 COMPONENTS Interpreter QUIET)

if(NOT DEFINED PHX_EMBED_SCRIPT)
    set(PHX_EMBED_SCRIPT ${PROJECT_SOURCE_DIR}/scripts/embed_spirv.py)
endif()

set(PHX_SHADER_OUTPUT_DIR ${CMAKE_BINARY_DIR}/shaders_generated)
file(MAKE_DIRECTORY ${PHX_SHADER_OUTPUT_DIR})

# phx_add_shaders(<target> <shader files...>)
# Each shader is embedded into a generated header <name>.spv.h.
function(phx_add_shaders target)
    if(NOT PHX_HAVE_GLSLANG OR NOT Python3_Interpreter_FOUND)
        message(WARNING "Shader toolchain missing: shaders for '${target}' are not embedded")
        return()
    endif()
    set(generated_headers)
    foreach(shader ${ARGN})
        get_filename_component(shader_file ${shader} NAME)
        string(REPLACE "." "_" shader_name ${shader_file})
        get_filename_component(shader_path ${shader} ABSOLUTE BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
        set(spv ${PHX_SHADER_OUTPUT_DIR}/${shader_name}.spv)
        set(hdr ${PHX_SHADER_OUTPUT_DIR}/${shader_name}.spv.h)
        add_custom_command(
            OUTPUT ${spv}
            COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.1
                    -o ${spv} ${shader_path}
            DEPENDS ${shader_path}
            COMMENT "Compiling shader ${shader}"
            VERBATIM)
        add_custom_command(
            OUTPUT ${hdr}
            COMMAND ${Python3_EXECUTABLE}
                    ${PHX_EMBED_SCRIPT}
                    ${spv} ${hdr} ${shader_name}
            DEPENDS ${spv} ${PHX_EMBED_SCRIPT}
            COMMENT "Embedding shader ${shader_name}"
            VERBATIM)
        list(APPEND generated_headers ${hdr})
    endforeach()
    add_custom_target(${target}_shaders DEPENDS ${generated_headers})
    add_dependencies(${target} ${target}_shaders)
    target_include_directories(${target} PRIVATE ${PHX_SHADER_OUTPUT_DIR})
    target_compile_definitions(${target} PRIVATE PHX_HAS_EMBEDDED_SHADERS=1)
endfunction()
