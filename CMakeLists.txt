cmake_minimum_required(VERSION 3.21)

# ws-drivers-embedded-c — component drivers for any MCU. See CATALOG.md for what exists.
project(ws-drivers-embedded-c
    VERSION 0.1.0
    DESCRIPTION "MCU-neutral component drivers for Embedded C"
    LANGUAGES C)

foreach(_dep ws-error-embedded-c ws-io-embedded-c)
    if(NOT TARGET ${_dep})
        string(REGEX REPLACE "^ws-(.*)-embedded-c$" "WS_\\1_DIR" _var "${_dep}")
        string(TOUPPER "${_var}" _var)
        set(${_var} "" CACHE PATH "Path to a ${_dep} checkout")
        if(NOT EXISTS "${${_var}}/CMakeLists.txt")
            message(FATAL_ERROR "ws-drivers-embedded-c: set -D${_var}=<${_dep} checkout>")
        endif()
        add_subdirectory("${${_var}}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/${_dep}")
    endif()
endforeach()

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    set(_standalone ON)
    if(NOT CMAKE_CROSSCOMPILING)
        enable_testing()
    endif()
else()
    set(_standalone OFF)
endif()

# ws_add_driver(<category> <name>)
#
# Defines the static library ws-driver-<name>. As a dependency nothing is built unless a target
# links it, so a project pays only for the drivers it uses.
function(ws_add_driver category name)
    set(_dir "${CMAKE_CURRENT_SOURCE_DIR}/drivers/${category}/${name}")
    set(_target ws-driver-${name})
    if(_standalone)
        add_library(${_target} STATIC "${_dir}/src/${name}.c")
    else()
        add_library(${_target} STATIC EXCLUDE_FROM_ALL "${_dir}/src/${name}.c")
    endif()
    set_target_properties(${_target} PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_include_directories(${_target} PUBLIC "${_dir}/include")
    target_link_libraries(${_target} PUBLIC ws-error-embedded-c ws-io-embedded-c)
    target_compile_options(${_target} PRIVATE -Wall -Wextra -Werror)

    if(_standalone AND NOT CMAKE_CROSSCOMPILING)
        file(GLOB _examples CONFIGURE_DEPENDS "${_dir}/examples/*.c")
        foreach(_src "${_dir}/tests/${name}_test.c" ${_examples})
            get_filename_component(_stem "${_src}" NAME_WE)
            if(NOT _stem STREQUAL "${name}_test")
                set(_stem "${name}_example_${_stem}")
            endif()
            add_executable(${_stem} "${_src}")
            set_target_properties(${_stem} PROPERTIES C_STANDARD 17 C_EXTENSIONS OFF)
            target_link_libraries(${_stem} PRIVATE ${_target})
            target_compile_options(${_stem} PRIVATE -Wall -Wextra -Werror)
            add_test(NAME ${_stem} COMMAND ${_stem})
            set_tests_properties(${_stem} PROPERTIES TIMEOUT 10)
        endforeach()
    endif()
endfunction()

ws_add_driver(temperature max31855)
