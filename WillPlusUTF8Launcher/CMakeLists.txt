cmake_minimum_required(VERSION 3.10)

project(willplus_utf8_launcher)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Must be built as 32-bit")
endif()

add_compile_options(/EHsc)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(common)
add_subdirectory(willplus_utf8_launcher)
add_subdirectory(willplus_utf8_launcher_dll)
add_subdirectory(external/detours)
add_subdirectory(external/nlohmann)
