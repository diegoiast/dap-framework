cmake_minimum_required(VERSION 3.20)
project(dap-framework VERSION 0.1.0 LANGUAGES C CXX)

option(DAP_BUILD_PROCESS "Build dap-process, which starts debug adapters" OFF)
option(DAP_BUILD_EXAMPLES "Build the examples (also builds dap-process)" OFF)
option(DAP_BUILD_TESTS "Build the tests (also builds dap-process)" OFF)
option(DAP_SANITIZE "Use the address and undefined behavior sanitizers" OFF)

if(DAP_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

function(dap_target_options target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive-)
        target_compile_options(${target} PUBLIC /EHsc)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

# Use the nlohmann/json of the parent project if it has one, as two versions in a program
# are a problem
if(NOT TARGET nlohmann_json::nlohmann_json)
    add_library(dap-json INTERFACE)
    target_include_directories(dap-json SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
    add_library(nlohmann_json::nlohmann_json ALIAS dap-json)
endif()

add_library(dap STATIC
    dap/client.cpp
    dap/client.h
    dap/message_reader.cpp
    dap/message_reader.h
    dap/types.cpp
    dap/types.h
    dap/utf8.cpp
    dap/utf8.h
)
add_library(dap::dap ALIAS dap)
target_include_directories(dap PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(dap PUBLIC nlohmann_json::nlohmann_json)
dap_target_options(dap)

if(DAP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
