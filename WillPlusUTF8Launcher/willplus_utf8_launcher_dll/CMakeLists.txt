cmake_minimum_required(VERSION 3.10)

add_library(willplus_utf8_launcher_dll SHARED
    dllmain.cpp
    log.cpp
    patch.cpp
    registry.cpp
    startup_dialog.rc
    games/anatano.cpp
)

target_precompile_headers(willplus_utf8_launcher_dll PRIVATE
    pch.h
)

target_include_directories(willplus_utf8_launcher_dll PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(willplus_utf8_launcher_dll PRIVATE
    common
    detours
    nlohmann_json
)

target_compile_definitions(willplus_utf8_launcher_dll PRIVATE
    _CRT_SECURE_NO_WARNINGS
)

target_compile_options(willplus_utf8_launcher_dll PRIVATE
    /Zi
)

target_link_options(willplus_utf8_launcher_dll PRIVATE
    /DEBUG /OPT:REF /OPT:ICF
)

set_target_properties(willplus_utf8_launcher_dll PROPERTIES
    RUNTIME_OUTPUT_NAME "willplus_utf8_launcher"
)
