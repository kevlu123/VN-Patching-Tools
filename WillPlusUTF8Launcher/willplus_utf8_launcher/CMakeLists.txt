cmake_minimum_required(VERSION 3.10)

add_executable(willplus_utf8_launcher WIN32
    main.cpp
)

target_link_libraries(willplus_utf8_launcher PRIVATE
    common
    detours
    nlohmann_json
)