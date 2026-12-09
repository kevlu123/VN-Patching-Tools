#pragma once
#include <filesystem>
#include <string_view>
#include <string>

struct util_t
{
    util_t() = delete;
    static std::string string_replace_all(std::string_view str, std::string_view from, std::string_view to);
    static std::filesystem::path get_exe_dir();
    static std::filesystem::path get_user_dir();
    static std::filesystem::path get_save_dir_parent();
    [[noreturn]] static void fatal_error(std::string_view utf8_msg);
};