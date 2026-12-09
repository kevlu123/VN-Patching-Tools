#include "config.h"
#include "util.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include "detours.h"

int APIENTRY WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPSTR     lpCmdLine,
    int       nCmdShow)
{
    std::filesystem::current_path(util_t::get_exe_dir());

    const config_t& config = config_t::get_instance();
    auto this_dir = util_t::get_exe_dir();
    auto exe_path = this_dir / std::u8string_view((const char8_t*)config.exe.c_str());
    auto dll_path = this_dir / L"willplus_utf8_launcher.dll";

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    bool success = DetourCreateProcessWithDllExW(
        exe_path.c_str(),
        GetCommandLineW(),
        NULL,
        NULL,
        TRUE,
        CREATE_DEFAULT_ERROR_MODE,
        NULL,
        this_dir.wstring().c_str(),
        &si,
        &pi,
        dll_path.string().c_str(),
        NULL);
    if (!success)
    {
        util_t::fatal_error("Failed to start process: " + std::to_string(GetLastError()));
        return 1;
    }
    return 0;
}
