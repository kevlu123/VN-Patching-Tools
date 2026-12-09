#include "util.h"
#include "encoding.h"
#include <array>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <shlobj.h>

std::string util_t::string_replace_all(std::string_view str, std::string_view from, std::string_view to)
{
    std::string result(str);
    size_t pos = 0;
    while ((pos = result.find(from, pos)) != std::string::npos)
    {
        result.replace(pos, from.length(), to);
        pos += to.length();
    }
    return result;
}

std::filesystem::path util_t::get_exe_dir()
{
    std::array<wchar_t, 1024> this_path_str{};
    GetModuleFileNameW(NULL, this_path_str.data(), (DWORD)this_path_str.size());
    return std::filesystem::path(this_path_str.data()).parent_path();
}

std::filesystem::path util_t::get_user_dir()
{
    wchar_t* path = nullptr;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_Profile, 0, NULL, &path);
    if (FAILED(hr))
    {
        util_t::fatal_error("Failed to get user directory");
    }
    std::filesystem::path user_dir(path);
    CoTaskMemFree(path);
    return user_dir;
}

std::filesystem::path util_t::get_save_dir_parent()
{
    return util_t::get_user_dir() / L"Saved Games" / L"WillPlus";
}

void util_t::fatal_error(std::string_view utf8_msg)
{
    MessageBoxW(
        NULL,
        encoding_utf8_to_utf16(utf8_msg.data(), utf8_msg.size()).pointer(),
        NULL,
        MB_OK | MB_ICONERROR);
    std::quick_exit(1);
}
