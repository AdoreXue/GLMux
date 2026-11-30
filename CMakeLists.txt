cmake_minimum_required(VERSION 3.20)
project(GLMux LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(GLMUX_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated")

if(NOT EXISTS "${GLMUX_GENERATED_DIR}/glmux_dispatch.c")
    message(FATAL_ERROR
        "Generated sources are missing.\n"
        "Run: python3 codegen/gen_dispatch.py --xml codegen/gl.xml --out generated")
endif()

add_library(GLMux SHARED
    shim/glmux_boot.c
    shim/glmux_egl.c
    "${GLMUX_GENERATED_DIR}/glmux_dispatch.c"
    "${GLMUX_GENERATED_DIR}/glmux_lookup.c"
)

target_include_directories(GLMux PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/shim"
    "${GLMUX_GENERATED_DIR}"
)

target_compile_options(GLMux PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -fno-strict-aliasing
)

target_link_libraries(GLMux PRIVATE log dl)

# Android 15 devices may run with 16 KB pages; a .so aligned for 4 KB will
# refuse to load there.
target_link_options(GLMux PRIVATE
    -Wl,-z,max-page-size=16384
    -Wl,-z,common-page-size=16384
)

set_target_properties(GLMux PROPERTIES
    OUTPUT_NAME "GLMux"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
