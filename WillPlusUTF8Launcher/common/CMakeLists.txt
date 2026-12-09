cmake_minimum_required(VERSION 3.10)

add_library(common STATIC
    config.cpp
    encoding.cpp
    util.cpp
)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(common PUBLIC
    nlohmann_json
)
