add_executable(dap-debug debug.cpp)
target_link_libraries(dap-debug PRIVATE dap-process)
dap_target_options(dap-debug)
