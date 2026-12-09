#pragma once
#include <string>
#include <filesystem>

#include "json.hpp"

struct font_size_t
{
    int w;
    int h;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(font_size_t,
    w,
    h
)

struct config_t
{
    static const config_t& get_instance();

    std::string patch;
    std::string exe;

    std::string app_name;
    std::string save_dir;
    std::string font_face;
    font_size_t save_preview_font_size;
    font_size_t config_sample_font_size;
    font_size_t regular_font_size;
    font_size_t choice_font_size;
    std::string menu_sample_text;
    std::string menu_sample_text_name;

    int log_level;
    bool enable_log_file;
    bool enable_console;
    bool wait_for_debugger;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(config_t,
    patch,
    exe,

    app_name,
    save_dir,
    font_face,
    save_preview_font_size,
    config_sample_font_size,
    regular_font_size,
    choice_font_size,
    menu_sample_text,
    menu_sample_text_name,

    log_level,
    enable_log_file,
    enable_console,
    wait_for_debugger
)
