#include "pch.h"
#include "patch.h"
#include "config.h"

__declspec(dllexport)
void WINAPI MyDetourFinishHelperProcess(HWND hWnd, HINSTANCE hInst, LPSTR args, INT cmdShow)
{
    DetourFinishHelperProcess(hWnd, hInst, args, cmdShow);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    if (DetourIsHelperProcess())
    {
        return TRUE;
    }

    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
    {
        patch_t::set_dll_hmodule(hModule);
        log_init();

        const config_t& config = config_t::get_instance();
        patch_t* app_patch = patch_t::get_patch(config.patch);
        if (!app_patch)
        {
            util_t::fatal_error("Unknown patch: " + config.patch);
        }

        uint32_t rdata_old_protect = patch_t::set_virtual_protect(".rdata", PAGE_READWRITE);
        uint32_t text_old_protect = patch_t::set_virtual_protect(".text", PAGE_EXECUTE_READWRITE);
        DetourRestoreAfterWith();
        DetourTransactionBegin();
        DetourUpdateThread(GetCurrentThread());
        app_patch->apply();
        DetourTransactionCommit();
        patch_t::set_virtual_protect(".rdata", rdata_old_protect);
        patch_t::set_virtual_protect(".text", text_old_protect);

        if (config.wait_for_debugger)
        {
            LOG_INFO("Waiting for debugger to attach...");
            while (!IsDebuggerPresent())
            {
                Sleep(100);
            }
            LOG_INFO("Debugger attached.");
        }
        break;
    }
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }

    return TRUE;
}
