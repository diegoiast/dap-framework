function(dap_test name)
    add_executable(${name} ${name}.cpp test.h)
    target_link_libraries(${name} PRIVATE dap)
    dap_target_options(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()

dap_test(message_reader_test)
dap_test(utf8_test)
dap_test(types_test)
dap_test(client_test)
# Repeats real sessions, without the adapters. See live_test.cpp
dap_test(recording_test)
target_compile_definitions(recording_test PRIVATE
    RECORDINGS="${CMAKE_CURRENT_SOURCE_DIR}/recordings"
)

dap_test(process_test)
target_link_libraries(process_test PRIVATE dap-process)

# Debugs a small program using real adapters. A test is skipped if its adapter does not work.
add_executable(debuggee debuggee.cpp)
if(MSVC)
    target_compile_options(debuggee PRIVATE /Zi /Od)
    target_link_options(debuggee PRIVATE /DEBUG)
else()
    target_compile_options(debuggee PRIVATE -g -O0)
endif()
if(DAP_SANITIZE)
    # The address sanitizer uses signals, and the debugger stops on them
    target_compile_options(debuggee PRIVATE -fno-sanitize=all)
    target_link_options(debuggee PRIVATE -fno-sanitize=all)
endif()

add_executable(live_test live_test.cpp session.h test.h)
target_link_libraries(live_test PRIVATE dap-process)
target_compile_definitions(live_test PRIVATE
    DEBUGGEE_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/debuggee.cpp"
    DEBUGGEE_PROGRAM="$<TARGET_FILE:debuggee>"
)
dap_target_options(live_test)
add_dependencies(live_test debuggee)

find_program(DAP_GDB gdb)
find_program(DAP_LLDB NAMES lldb-dap lldb-dap-20 lldb-dap-19 lldb-dap-18)

function(dap_live_test name)
    add_test(NAME ${name} COMMAND live_test ${ARGN})
    set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endfunction()

if(DAP_GDB AND NOT MSVC) # gdb does not find the lines of programs built by MSVC
    dap_live_test(live_gdb "${DAP_GDB}" -q -i dap)
endif()
if(DAP_LLDB)
    dap_live_test(live_lldb "${DAP_LLDB}")
endif()
