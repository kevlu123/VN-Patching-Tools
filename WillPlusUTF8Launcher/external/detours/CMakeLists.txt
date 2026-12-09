cmake_minimum_required(VERSION 3.10)

add_library(detours STATIC
    creatwth.cpp
    detours.cpp
    disasm.cpp
    disolx86.cpp
    image.cpp
    modules.cpp
)

target_include_directories(detours PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
