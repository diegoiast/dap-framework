cmake_minimum_required(VERSION 3.20)
project(dap-framework VERSION 0.1.0 LANGUAGES C CXX)

option(DAP_BUILD_PROCESS "Build dap-process, which starts debug adapters" OFF)
option(DAP_BUILD_EXAMPLES "Build the examples (also builds dap-process)" OFF)
option(DAP_BUILD_TESTS "Build the tests (also builds dap-process)" OFF)
option(DAP_BUNDLED_JSON "Use the bundled nlohmann/json, OFF to use find_package()" ON)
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
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

# Use the nlohmann/json of the parent project if it has one, as two versions in a program
# are a problem
if(NOT TARGET nlohmann_json::nlohmann_json)
    if(DAP_BUNDLED_JSON)
        add_library(dap-json INTERFACE)
        target_include_directories(dap-json SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
        add_library(nlohmann_json::nlohmann_json ALIAS dap-json)
    else()
        find_package(nlohmann_json REQUIRED)
        # The parent project links to it through dap, so it must see it too
        set_target_properties(nlohmann_json::nlohmann_json PROPERTIES IMPORTED_GLOBAL TRUE)
    endif()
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

if(DAP_BUILD_PROCESS OR DAP_BUILD_EXAMPLES OR DAP_BUILD_TESTS)
    # In a function, so these do not change the settings of the parent project
    function(dap_add_reproc)
        set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
        set(BUILD_SHARED_LIBS OFF)
        set(REPROC++ ON)
        set(REPROC_INSTALL OFF)
        add_subdirectory(third_party/reproc EXCLUDE_FROM_ALL)
    endfunction()
    dap_add_reproc()

    add_library(dap-process STATIC dap/process.cpp dap/process.h)
    add_library(dap::process ALIAS dap-process)
    target_link_libraries(dap-process PUBLIC dap PRIVATE reproc++)
    dap_target_options(dap-process)
endif()

if(DAP_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(DAP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
