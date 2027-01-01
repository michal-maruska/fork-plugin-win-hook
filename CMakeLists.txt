cmake_minimum_required(VERSION 3.20)
project(fork_windows_hook)


find_package(forking_machine CONFIG REQUIRED)

option(FORK_KEY_LOG "Compile in key logging (for debugging, never for releases)" OFF)

# the hook needs Win32; the tests build anywhere
if(WIN32)
    add_executable(fork-windows-hook WIN32 src/main.cpp)
    target_link_libraries(fork-windows-hook PRIVATE forking_machine::forking_machine)
    set_target_properties(fork-windows-hook PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        MSVC_RUNTIME_LIBRARY "MultiThreaded"
    )

    target_compile_definitions(fork-windows-hook PRIVATE UNICODE _UNICODE NOMINMAX)
    target_compile_definitions(fork-windows-hook PRIVATE _WIN32_WINNT=0x0A00 WINVER=0x0A00)  # targets Win10+
    target_compile_definitions(fork-windows-hook PRIVATE FORK_KEY_LOG=$<BOOL:${FORK_KEY_LOG}>)
endif()

include(CTest)  # BUILD_TESTING, ON by default
if(BUILD_TESTING)
    add_executable(layer_test test/layer_test.cpp)
    target_include_directories(layer_test PRIVATE src)
    target_link_libraries(layer_test PRIVATE forking_machine::forking_machine)
    set_target_properties(layer_test PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        MSVC_RUNTIME_LIBRARY "MultiThreaded"
    )
    add_test(NAME layer_test COMMAND layer_test)
endif()

# Concept:
# target_compile_features(forking_machine INTERFACE cxx_std_20)
