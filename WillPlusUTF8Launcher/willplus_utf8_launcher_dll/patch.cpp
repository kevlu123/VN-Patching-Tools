#include "pch.h"
#include "patch.h"
#include "config.h"

static patch_t* instance = nullptr;
static HMODULE dll_hmodule = nullptr;
static std::unordered_map<std::string, patch_t*> patches;

static auto original_MessageBoxA = MessageBoxA;
static int __stdcall override_MessageBoxA(
    HWND    hWnd,
    LPCSTR  lpText,
    LPCSTR  lpCaption,
    UINT    uType
)
{
    const config_t& config = config_t::get_instance();
    LOG_FN_IN_INFO(
        hWnd,
        encoding_sjis_to_utf8(lpText),
        encoding_sjis_to_utf8(lpCaption),
        uType);
    int ret = MessageBoxW(
        hWnd,
        encoding_sjis_to_utf16(lpText).pointer(),
        encoding_utf8_to_utf16(config.app_name.c_str()).pointer(),
        uType);
    return LOG_FN_OUT_INFO(ret);
}

static auto original_DialogBoxParamA = DialogBoxParamA;
static INT_PTR __stdcall override_DialogBoxParamA(
    HINSTANCE hInstance,
    LPCSTR    lpTemplateName,
    HWND      hWndParent,
    DLGPROC   lpDialogFunc,
    LPARAM    dwInitParam
)
{
    LOG_FN_IN_INFO(
        hInstance,
        encoding_sjis_to_utf8(lpTemplateName),
        hWndParent,
        lpDialogFunc,
        dwInitParam);
    INT_PTR ret;
    if (string_or_atom_t::pointer_is_atom(lpTemplateName))
    {
        ret = DialogBoxParamW(
            patch_t::get_dll_hmodule(),
            (LPCWSTR)lpTemplateName,
            hWndParent,
            lpDialogFunc,
            dwInitParam);
    }
    else
    {
        ret = original_DialogBoxParamA(
            hInstance,
            lpTemplateName,
            hWndParent,
            lpDialogFunc,
            dwInitParam);
    }
    return LOG_FN_OUT_INFO(ret);
}

static auto original_SendDlgItemMessageA = SendDlgItemMessageA;
static LRESULT __stdcall override_SendDlgItemMessageA(
    HWND   hDlg,
    int    nIDDlgItem,
    UINT   Msg,
    WPARAM wParam,
    LPARAM lParam
)
{
    LOG_FN_IN_INFO(
        hDlg,
        nIDDlgItem,
        Msg,
        wParam,
        lParam);
    LRESULT ret;
    if (Msg == CB_ADDSTRING)
    {
        LOG_INFO("Converting encoding for SendDlgItemMessageA CB_ADDSTRING");
        ret = SendDlgItemMessageW(
            hDlg,
            nIDDlgItem,
            Msg,
            wParam,
            (LPARAM)encoding_sjis_to_utf16((const char*)lParam).pointer());
    }
    else
    {
        ret = SendDlgItemMessageW(
            hDlg,
            nIDDlgItem,
            Msg,
            wParam,
            lParam);
    }
    return LOG_FN_OUT_INFO(ret);
}

struct window_proc_override_t
{
    wstring_or_atom_t class_name;
    WNDPROC original_window_proc;
    std::vector<HWND> instances;
};
static std::mutex window_proc_overrides_mutex;
static std::vector<window_proc_override_t> window_proc_overrides;
static LRESULT WINAPI override_WindowProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) {
    LOG_FN_IN_TRACE(
        hWnd,
        Msg,
        wParam,
        lParam);

    WNDPROC window_proc = DefWindowProcW;

    {
        std::lock_guard<std::mutex> lock(window_proc_overrides_mutex);
        for (const auto& override : window_proc_overrides)
        {
            if (std::find(override.instances.begin(), override.instances.end(), hWnd) != override.instances.end())
            {
                window_proc = override.original_window_proc;
                break;
            }
        }
    }

    if (window_proc == DefWindowProcW)
    {
        LOG_TRACE("No override found for window %p, using DefWindowProcW. msg: %08X", hWnd, Msg);
    }
    else
    {
        LOG_TRACE("Found override for window %p, using original window proc. msg: %08X", hWnd, Msg);
    }

    return LOG_FN_OUT_TRACE(window_proc(hWnd, Msg, wParam, lParam));
}

static auto original_RegisterClassExA = RegisterClassExA;
static ATOM __stdcall override_RegisterClassExA(const WNDCLASSEXA* lpwcx)
{
    LOG_FN_IN_INFO(
        lpwcx);
    auto menu_name = encoding_sjis_to_utf16(lpwcx->lpszMenuName);
    auto class_name = encoding_sjis_to_utf16(lpwcx->lpszClassName);
    WNDCLASSEXW wcw{};
    wcw.cbSize = sizeof(wcw);
    wcw.style = lpwcx->style;
    wcw.lpfnWndProc = override_WindowProc;
    wcw.cbClsExtra = lpwcx->cbClsExtra;
    wcw.cbWndExtra = lpwcx->cbWndExtra;
    wcw.hInstance = lpwcx->hInstance;
    wcw.hIcon = lpwcx->hIcon;
    wcw.hCursor = lpwcx->hCursor;
    wcw.hbrBackground = lpwcx->hbrBackground;
    wcw.lpszMenuName = menu_name.pointer();
    wcw.lpszClassName = class_name.pointer();
    wcw.hIconSm = lpwcx->hIconSm;
    ATOM ret = RegisterClassExW(&wcw);
    std::lock_guard<std::mutex> lock(window_proc_overrides_mutex);
    window_proc_overrides.push_back(window_proc_override_t{
        std::move(class_name),
        lpwcx->lpfnWndProc,
        {},
    });
    return LOG_FN_OUT_INFO(ret);
}

static auto original_CreateWindowExA = CreateWindowExA;
static HWND __stdcall override_CreateWindowExA(
    DWORD     dwExStyle,
    LPCSTR    lpClassName,
    LPCSTR    lpWindowName,
    DWORD     dwStyle,
    int       X,
    int       Y,
    int       nWidth,
    int       nHeight,
    HWND      hWndParent,
    HMENU     hMenu,
    HINSTANCE hInstance,
    LPVOID    lpParam
    )
{
    const config_t& config = config_t::get_instance();
    auto class_name = encoding_sjis_to_utf16(lpClassName);
    auto window_name_utf8 = string_or_atom_t::from_string(config.app_name);
    auto window_name_utf16 = encoding_utf8_to_utf16(config.app_name.c_str());

    LOG_FN_IN_INFO(
        dwExStyle,
        encoding_sjis_to_utf8(lpClassName),
        encoding_sjis_to_utf8(lpWindowName),
        dwStyle,
        X, Y,
        nWidth, nHeight,
        hWndParent,
        hMenu,
        hInstance,
        lpParam);

    HWND hwnd = CreateWindowExW(
        dwExStyle,
        class_name.pointer(),
        window_name_utf16.pointer(),
        dwStyle,
        X, Y,
        nWidth, nHeight,
        hWndParent,
        hMenu,
        hInstance,
        lpParam);
    if (hwnd != nullptr)
    {
        std::lock_guard<std::mutex> lock(window_proc_overrides_mutex);
        for (auto& override : window_proc_overrides)
        {
            if (!override.class_name.string.empty()
                && override.class_name.string == class_name.string)
            {
                LOG_INFO("Overriding WNDPROC for class=\"%s\" hWnd=<0x%p>",
                    encoding_utf16_to_utf8(class_name.pointer()).pointer(),
                    hwnd);
                override.instances.push_back(hwnd);
                break;
            }
        }
    }
    return LOG_FN_OUT_INFO(hwnd);
}

static auto original_CreateMutexA = CreateMutexA;
static HANDLE __stdcall override_CreateMutexA(
    LPSECURITY_ATTRIBUTES lpMutexAttributes,
    BOOL                  bInitialOwner,
    LPCSTR                lpName
)
{
    LOG_FN_IN_INFO(
        lpMutexAttributes,
        bInitialOwner,
        encoding_sjis_to_utf8(lpName));
    HANDLE ret;
    if (patch_t::get_instance()->get_app_name_addr() == lpName)
    {
        const config_t& config = config_t::get_instance();
        ret = CreateMutexW(
            lpMutexAttributes,
            bInitialOwner,
            encoding_utf8_to_utf16(config.app_name.c_str()).pointer());
    }
    else
    {
        ret = CreateMutexW(
            lpMutexAttributes,
            bInitialOwner,
            encoding_sjis_to_utf16(lpName).pointer());
    }
    return LOG_FN_OUT_INFO(ret);
}

static auto original_FindWindowA = FindWindowA;
static HWND __stdcall override_FindWindowA(
    LPCSTR lpClassName,
    LPCSTR lpWindowName
)
{
    LOG_FN_IN_INFO(
        encoding_sjis_to_utf8(lpClassName),
        encoding_sjis_to_utf8(lpWindowName));
    HWND ret;
    if (patch_t::get_instance()->get_app_name_addr() == lpWindowName)
    {
        const config_t& config = config_t::get_instance();
        ret = FindWindowW(
            encoding_sjis_to_utf16(lpClassName).pointer(),
            encoding_utf8_to_utf16(config.app_name.c_str()).pointer());
    }
    else
    {
        ret = FindWindowW(
            encoding_sjis_to_utf16(lpClassName).pointer(),
            encoding_sjis_to_utf16(lpWindowName).pointer());
    }
    return LOG_FN_OUT_INFO(ret);
}

static auto original_SetWindowTextA = SetWindowTextA;
static BOOL __stdcall override_SetWindowTextA(
    HWND    hWnd,
    LPCSTR  lpString
)
{
    LOG_FN_IN_INFO(
        hWnd,
        encoding_sjis_to_utf8(lpString));
    BOOL ret = SetWindowTextW(
        hWnd,
        encoding_sjis_to_utf16(lpString).pointer());
    return LOG_FN_OUT_INFO(ret);
}

static auto original_LoadStringA = LoadStringA;
static int __stdcall override_LoadStringA(
    HINSTANCE hInstance,
    UINT      uID,
    LPSTR     lpBuffer,
    int       cchBufferMax
)
{
    LOG_FN_IN_DEBUG(
        hInstance,
        uID,
        lpBuffer,
        cchBufferMax);
    std::wstring utf16(cchBufferMax, 0);
    int ret = LoadStringW(hInstance, uID, utf16.data(), cchBufferMax);
    if (ret > 0)
    {
        std::string sjis = encoding_utf16_to_sjis(utf16.c_str()).string;
        strncpy_s(lpBuffer, cchBufferMax, sjis.c_str(), cchBufferMax - 1);
        lpBuffer[cchBufferMax - 1] = '\0';
        ret = (int)strlen(lpBuffer);
    }
    return LOG_FN_OUT_DEBUG(ret, encoding_utf16_to_utf8(utf16.c_str()));
}

static std::wstring fixup_save_path(std::string mixed_sjis_and_utf8_path)
{
    const config_t& config = config_t::get_instance();
    std::string mixed_utf8_and_double_utf8_path = encoding_sjis_to_utf8(mixed_sjis_and_utf8_path.c_str()).string;
    std::string search_double_utf8 = encoding_sjis_to_utf8(config.app_name.c_str()).string;
    std::string utf8_path = util_t::string_replace_all(mixed_utf8_and_double_utf8_path, search_double_utf8, config.app_name);

    auto default_save_dir = util_t::get_save_dir_parent() / std::u8string_view((const char8_t*)config.app_name.c_str());
    static std::string custom_save_dir = [&]
    {
        std::string dir = config.save_dir;
        dir = util_t::string_replace_all(dir, "$DEFAULT_SAVE_DIR_PARENT", (const char*)util_t::get_save_dir_parent().u8string().c_str());
        dir = util_t::string_replace_all(dir, "$USER_DIR", (const char*)util_t::get_user_dir().u8string().c_str());
        dir = util_t::string_replace_all(dir, "$EXE_DIR", (const char*)util_t::get_exe_dir().u8string().c_str());
        dir = util_t::string_replace_all(dir, "$APP_NAME", config.app_name);
        return dir;
    }();
    utf8_path = util_t::string_replace_all(utf8_path, (const char*)default_save_dir.u8string().c_str(), custom_save_dir);

    if (utf8_path != mixed_utf8_and_double_utf8_path)
    {
        LOG_INFO("Fixing up save path: %s -> %s", mixed_utf8_and_double_utf8_path.c_str(), utf8_path.c_str());
    }
    return encoding_utf8_to_utf16(utf8_path.c_str()).string;
}

static auto original_CreateFileA = CreateFileA;
static HANDLE __stdcall override_CreateFileA(
    LPCSTR                lpFileName,
    DWORD                 dwDesiredAccess,
    DWORD                 dwShareMode,
    LPSECURITY_ATTRIBUTES lpSecurityAttributes,
    DWORD                 dwCreationDisposition,
    DWORD                 dwFlagsAndAttributes,
    HANDLE                hTemplateFile
)
{
    LOG_FN_IN_DEBUG(
        encoding_sjis_to_utf8(lpFileName),
        dwDesiredAccess,
        dwShareMode,
        lpSecurityAttributes,
        dwCreationDisposition,
        dwFlagsAndAttributes,
        hTemplateFile);
    HANDLE ret = CreateFileW(
        fixup_save_path(lpFileName).c_str(),
        dwDesiredAccess,
        dwShareMode,
        lpSecurityAttributes,
        dwCreationDisposition,
        dwFlagsAndAttributes,
        hTemplateFile);
    return LOG_FN_OUT_DEBUG(ret);
}

static auto original_CreateDirectoryA = CreateDirectoryA;
static BOOL __stdcall override_CreateDirectoryA(
    LPCSTR                lpPathName,
    LPSECURITY_ATTRIBUTES lpSecurityAttributes
)
{
    LOG_FN_IN_INFO(
        encoding_sjis_to_utf8(lpPathName),
        lpSecurityAttributes);
    BOOL ret = CreateDirectoryW(
        fixup_save_path(lpPathName).c_str(),
        lpSecurityAttributes);
    return LOG_FN_OUT_INFO(ret);
}

static auto original_MultiByteToWideChar = MultiByteToWideChar;
static int __stdcall override_MultiByteToWideChar(
    UINT     CodePage,
    DWORD    dwFlags,
    LPCCH    lpMultiByteStr,
    int      cbMultiByte,
    LPWSTR   lpWideCharStr,
    int      cchWideChar
)
{
    LOG_FN_IN_TRACE(
        CodePage,
        dwFlags,
        lpMultiByteStr,
        cbMultiByte,
        lpWideCharStr,
        cchWideChar);
    int ret = original_MultiByteToWideChar(
        encoding_filter_codepage(CodePage),
        dwFlags,
        lpMultiByteStr,
        cbMultiByte,
        lpWideCharStr,
        cchWideChar);
    return LOG_FN_OUT_TRACE(ret);
}

static auto original_WideCharToMultiByte = WideCharToMultiByte;
static int __stdcall override_WideCharToMultiByte(
    UINT     CodePage,
    DWORD    dwFlags,
    LPCWCH   lpWideCharStr,
    int      cchWideChar,
    LPSTR    lpMultiByteStr,
    int      cbMultiByte,
    LPCCH    lpDefaultChar,
    LPBOOL   lpUsedDefaultChar
)
{
    LOG_FN_IN_TRACE(
        CodePage,
        dwFlags,
        lpWideCharStr,
        cchWideChar,
        lpMultiByteStr,
        cbMultiByte,
        lpDefaultChar,
        lpUsedDefaultChar);
    int ret = original_WideCharToMultiByte(
        encoding_filter_codepage(CodePage),
        dwFlags,
        lpWideCharStr,
        cchWideChar,
        lpMultiByteStr,
        cbMultiByte,
        lpDefaultChar,
        lpUsedDefaultChar);
    return LOG_FN_OUT_TRACE(ret);
}

static auto original_GetSystemDefaultLCID = GetSystemDefaultLCID;
static LCID __stdcall override_GetSystemDefaultLCID()
{
    LOG_FN_IN_INFO();
    LCID lcid = 0x411; // Japan
    return LOG_FN_OUT_INFO(lcid);
}

static auto original_GetGlyphOutlineA = GetGlyphOutlineA;
static DWORD __stdcall override_GetGlyphOutlineA(
    HDC     hdc,
    UINT    uChar,
    UINT    uFormat,
    LPGLYPHMETRICS lpgm,
    DWORD   cbBuffer,
    LPVOID  lpvBuffer,
    const MAT2 *lpmat2
)
{
    LOG_FN_IN_DEBUG(
        hdc,
        uChar,
        uFormat,
        lpgm,
        cbBuffer,
        lpvBuffer,
        lpmat2);

    uint32_t utf16_char;
    if (!encoding_is_char_utf8(uChar))
    {
        LOG_ERROR("%08X is not a valid UTF-8 character", uChar);
        utf16_char = 0xFFFD;
    }
    else
    {
        wstring_or_atom_t utf16 = encoding_utf8_to_utf16((const char*)&uChar);
        utf16_char = utf16.string.size() == 2
            ? ((uint32_t)utf16.string[0] << 16) | (uint32_t)utf16.string[1]
            : (uint32_t)utf16.string[0];
    }

    DWORD ret;
    if (utf16_char == 0x20 || utf16_char == 0x3000)
    {
        // The engine draws space characters as dots because the glyph has
        // zero size. Pretend space characters have a nonzero draw area so
        // that it doesn't draw a dot.
        ret = GetGlyphOutlineW(
            hdc,
            utf16_char,
            uFormat,
            lpgm,
            0,
            lpvBuffer,
            lpmat2);
        if (lpvBuffer == 0)
        {
            ret = 4;
        }
        if (lpvBuffer != nullptr)
        {
            memset(lpvBuffer, 0, cbBuffer);
        }
    }
    else
    {
        ret = GetGlyphOutlineW(
            hdc,
            utf16_char,
            uFormat,
            lpgm,
            cbBuffer,
            lpvBuffer,
            lpmat2);
    }
    return LOG_FN_OUT_DEBUG(ret, utf16_char, (const GLYPHMETRICS*)lpgm);
}

static auto original_GetTextMetricsA = GetTextMetricsA;
static BOOL __stdcall override_GetTextMetricsA(
    HDC          hdc,
    LPTEXTMETRICA lptm
)
{
    LOG_FN_IN_DEBUG(
        hdc,
        lptm);
    TEXTMETRICW tmw;
    BOOL ret = GetTextMetricsW(hdc, &tmw);
    if (ret)
    {
        lptm->tmHeight = tmw.tmHeight;
        lptm->tmAscent = tmw.tmAscent;
        lptm->tmDescent = tmw.tmDescent;
        lptm->tmInternalLeading = tmw.tmInternalLeading;
        lptm->tmExternalLeading = tmw.tmExternalLeading;
        lptm->tmAveCharWidth = tmw.tmAveCharWidth;
        lptm->tmMaxCharWidth = tmw.tmMaxCharWidth;
        lptm->tmWeight = tmw.tmWeight;
        lptm->tmOverhang = tmw.tmOverhang;
        lptm->tmDigitizedAspectX = tmw.tmDigitizedAspectX;
        lptm->tmDigitizedAspectY = tmw.tmDigitizedAspectY;
        lptm->tmFirstChar = (char)tmw.tmFirstChar;
        lptm->tmLastChar = (char)tmw.tmLastChar;
        lptm->tmDefaultChar = (char)tmw.tmDefaultChar;
        lptm->tmBreakChar = (char)tmw.tmBreakChar;
        lptm->tmItalic = tmw.tmItalic;
        lptm->tmUnderlined = tmw.tmUnderlined;
        lptm->tmStruckOut = tmw.tmStruckOut;
        lptm->tmPitchAndFamily = tmw.tmPitchAndFamily;
        lptm->tmCharSet = tmw.tmCharSet;
    }
    return LOG_FN_OUT_DEBUG(ret);
}

static auto original_CreateFontIndirectA = CreateFontIndirectA;
static HFONT __stdcall override_CreateFontIndirectA(
    const LOGFONTA *lplf
)
{
    LOG_FN_IN_DEBUG(
        lplf);

    const config_t& config = config_t::get_instance();
    LOGFONTW lf{};

    switch (lplf->lfWidth)
    {
    case 9:
        lf.lfWidth = config.save_preview_font_size.w;
        lf.lfHeight = config.save_preview_font_size.h;
        break;
    case 10:
        lf.lfWidth = config.config_sample_font_size.w;
        lf.lfHeight = config.config_sample_font_size.h;
        break;
    default:
        LOG_WARN("Unknown font size %d, using regular font size", lplf->lfWidth);
        [[fallthrough]];
    case 12:
        lf.lfWidth = config.regular_font_size.w;
        lf.lfHeight = config.regular_font_size.h;
        break;
    case 14:
        lf.lfWidth = config.choice_font_size.w;
        lf.lfHeight = config.choice_font_size.h;
        break;
    }

    lf.lfEscapement     = 0;
    lf.lfOrientation    = 0;

    lf.lfWeight         = FW_NORMAL;
    lf.lfItalic         = FALSE;
    lf.lfUnderline      = FALSE;
    lf.lfStrikeOut      = FALSE;

    lf.lfCharSet        = ANSI_CHARSET;
    lf.lfOutPrecision   = OUT_TT_ONLY_PRECIS;
    lf.lfClipPrecision  = CLIP_DEFAULT_PRECIS;
    lf.lfQuality        = CLEARTYPE_QUALITY;

    lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
    auto font_face = encoding_utf8_to_utf16(config.font_face.c_str());
    if (config.font_face.size() >= LF_FACESIZE)
    {
        LOG_ERROR("Font face name is too long: %s", config.font_face.c_str());
        font_face.string.resize(LF_FACESIZE - 1);
    }
    memcpy(lf.lfFaceName, font_face.string.c_str(), font_face.string.size() * sizeof(wchar_t));

    HFONT ret = CreateFontIndirectW(&lf);

    return LOG_FN_OUT_DEBUG(ret);
}

static bool intercept_registry_subkey(const char* subkey)
{
    patch_t* patch = patch_t::get_instance();
    return subkey != nullptr
        && patch->get_registry_key_name() != nullptr
        && patch->get_disp_registry_key_name() != nullptr
        && std::string_view(subkey).find("WillPlus") != std::string_view::npos;
}

static auto original_RegCreateKeyExA = RegCreateKeyExA;
static LSTATUS __stdcall override_RegCreateKeyExA(
    HKEY                        hKey,
    LPCSTR                      lpSubKey,
    DWORD                       Reserved,
    LPSTR                       lpClass,
    DWORD                       dwOptions,
    REGSAM                      samDesired,
    const LPSECURITY_ATTRIBUTES lpSecurityAttributes,
    PHKEY                       phkResult,
    LPDWORD                     lpdwDisposition
)
{
    if (intercept_registry_subkey(lpSubKey))
    {
        LOG_FN_IN_TRACE(
            hKey,
            encoding_sjis_to_utf8(lpSubKey),
            Reserved,
            lpClass,
            dwOptions,
            samDesired,
            lpSecurityAttributes,
            phkResult,
            lpdwDisposition);
        DWORD disposition;
        LSTATUS ret = registry_t::get_instance().RegCreateKeyExA(
            hKey,
            lpSubKey,
            Reserved,
            lpClass,
            dwOptions,
            samDesired,
            lpSecurityAttributes,
            phkResult,
            &disposition);
        if (lpdwDisposition)
        {
            *lpdwDisposition = disposition;
        }
        return LOG_FN_OUT_TRACE(ret, *phkResult, disposition);
    }
    return original_RegCreateKeyExA(
        hKey,
        lpSubKey,
        Reserved,
        lpClass,
        dwOptions,
        samDesired,
        lpSecurityAttributes,
        phkResult,
        lpdwDisposition);
}

static auto original_RegOpenKeyExA = RegOpenKeyExA;
static LSTATUS __stdcall override_RegOpenKeyExA(
    HKEY   hKey,
    LPCSTR lpSubKey,
    DWORD  ulOptions,
    REGSAM samDesired,
    PHKEY  phkResult
)
{
    if (intercept_registry_subkey(lpSubKey))
    {
        LOG_FN_IN_TRACE(
            hKey,
            encoding_sjis_to_utf8(lpSubKey),
            ulOptions,
            samDesired,
            phkResult);
        LSTATUS ret = registry_t::get_instance().RegOpenKeyExA(
            hKey,
            lpSubKey,
            ulOptions,
            samDesired,
            phkResult);
        return LOG_FN_OUT_TRACE(ret, *phkResult);
    }
    return original_RegOpenKeyExA(
        hKey,
        lpSubKey,
        ulOptions,
        samDesired,
        phkResult);
}

static auto original_RegCloseKey = RegCloseKey;
static LSTATUS __stdcall override_RegCloseKey(
    HKEY hKey
)
{
    registry_t& registry = registry_t::get_instance();
    if (registry.owns_handle(hKey))
    {
        LOG_FN_IN_TRACE(
            hKey);
        LSTATUS ret = registry.RegCloseKey(hKey);
        return LOG_FN_OUT_TRACE(ret);
    }
    return original_RegCloseKey(hKey);
}

static auto original_RegSetValueExA = RegSetValueExA;
static LSTATUS __stdcall override_RegSetValueExA(
    HKEY       hKey,
    LPCSTR     lpValueName,
    DWORD      Reserved,
    DWORD      dwType,
    const BYTE *lpData,
    DWORD      cbData
)
{
    registry_t& registry = registry_t::get_instance();
    if (registry.owns_handle(hKey))
    {
        switch (dwType)
        {
        case REG_SZ:
            LOG_FN_IN_INFO(
                hKey,
                encoding_sjis_to_utf8(lpValueName),
                Reserved,
                dwType,
                encoding_sjis_to_utf8((const char*)lpData, cbData),
                cbData);
            break;
        case REG_BINARY:
            LOG_FN_IN_INFO(
                hKey,
                encoding_sjis_to_utf8(lpValueName),
                Reserved,
                dwType,
                lpData,
                cbData);
            LOG_BYTES_INFO(lpData, cbData);
            break;
        case REG_DWORD:
            LOG_FN_IN_INFO(
                hKey,
                encoding_sjis_to_utf8(lpValueName),
                Reserved,
                dwType,
                cbData >= sizeof(DWORD) ? *(DWORD*)lpData : -1,
                sizeof(DWORD));
            break;
        default:
            LOG_FN_IN_INFO(
                hKey,
                encoding_sjis_to_utf8(lpValueName),
                Reserved,
                dwType,
                lpData,
                cbData);
            break;
        }
        LSTATUS ret = registry.RegSetValueExA(
            hKey,
            lpValueName,
            Reserved,
            dwType,
            lpData,
            cbData);
        return LOG_FN_OUT_INFO(ret);
    }
    return original_RegSetValueExA(
        hKey,
        lpValueName,
        Reserved,
        dwType,
        lpData,
        cbData);
}

static auto original_RegQueryValueExA = RegQueryValueExA;
static LSTATUS __stdcall override_RegQueryValueExA(
    HKEY    hKey,
    LPCSTR  lpValueName,
    LPDWORD lpReserved,
    LPDWORD lpType,
    LPBYTE  lpData,
    LPDWORD lpcbData
)
{
    registry_t& registry = registry_t::get_instance();
    if (registry.owns_handle(hKey))
    {
        LOG_FN_IN_TRACE(
            hKey,
            encoding_sjis_to_utf8(lpValueName),
            lpReserved,
            lpType,
            lpData,
            lpcbData);
        DWORD type;
        LSTATUS ret = registry.RegQueryValueExA(
            hKey,
            lpValueName,
            lpReserved,
            &type,
            lpData,
            lpcbData);
        if (lpType != nullptr)
        {
            *lpType = type;
        }
        if (lpData != nullptr && lpcbData != nullptr && ret == ERROR_SUCCESS)
        {
            switch (type)
            {
            case REG_SZ:
                LOG_INFO("REG_SZ: \"%s\" -> \"%s\"",
                    encoding_sjis_to_utf8(lpValueName).pointer(),
                    encoding_sjis_to_utf8((const char*)lpData, *lpcbData).pointer());
                break;
            case REG_BINARY:
                LOG_INFO("REG_BINARY: \"%s\" -> %d bytes",
                    encoding_sjis_to_utf8(lpValueName).pointer(),
                    (int)*lpcbData);
                LOG_BYTES_INFO(lpData, *lpcbData);
                break;
            case REG_DWORD:
                LOG_TRACE("REG_DWORD: \"%s\" -> 0x%08X",
                    encoding_sjis_to_utf8(lpValueName).pointer(),
                    *(DWORD*)lpData);
                break;
            }
        }
        return LOG_FN_OUT_TRACE(ret);
    }
    return original_RegQueryValueExA(
        hKey,
        lpValueName,
        lpReserved,
        lpType,
        lpData,
        lpcbData);
}

static const uint8_t definition_operator_new[] = { 0x8b, 0xff, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c, 0xeb, 0x0d, 0xff, 0x75, 0x08, 0xe8, 0xaa, 0x62, 0x00, 0x00, 0x59, 0x85, 0xc0, 0x74, 0x0f, 0xff, 0x75, 0x08, 0xe8, 0xf1, 0xfe, 0xff, 0xff, 0x59, 0x85, 0xc0, 0x74, 0xe6, 0xc9, 0xc3, 0xf6, 0x05, 0x44, 0x38, 0x4f, 0x00, 0x01, 0xbe, 0x38, 0x38, 0x4f, 0x00, 0x75, 0x19, 0x83, 0x0d, 0x44, 0x38, 0x4f, 0x00, 0x01, 0x8b, 0xce, 0xe8, 0xa3, 0xff, 0xff, 0xff, 0x68, 0x75, 0x8b, 0x4b, 0x00, 0xe8, 0xf5, 0x0a, 0x00, 0x00, 0x59, 0x56, 0x8d, 0x4d, 0xf4, 0xe8, 0xb7, 0xa5, 0xfb, 0xff, 0x68, 0x44, 0xbb, 0x4d, 0x00, 0x8d, 0x45, 0xf4, 0x50, 0xe8, 0x74, 0x32, 0x00, 0x00, 0xcc };
static auto original_operator_new = (void*(__cdecl *)(unsigned int))0x00484123;
static void* override_operator_new(unsigned int size)
{
    if (size == (0x10000 * 0x18) + 0x444)
    {
        LOG_INFO("%s: Allocating larger glyph cache for unicode codepoints", __func__);
        size = (0x110000 * 0x18) + 0x444;
    }
    return original_operator_new(size);
}

static const uint8_t definition_findfirst64i32[] = { 0x8b, 0xff, 0x55, 0x8b, 0xec, 0x81, 0xec, 0x44, 0x01, 0x00, 0x00, 0xa1, 0x30, 0x02, 0x4e, 0x00, 0x33, 0xc5, 0x89, 0x45, 0xfc, 0x8b, 0x45, 0x08, 0x56, 0x8b, 0x75, 0x0c, 0x57, 0x33, 0xff, 0x3b, 0xf7, 0x75, 0x20, 0xe8, 0x9d, 0x34, 0x00, 0x00, 0x57, 0x57, 0x57, 0x57, 0x57, 0xc7, 0x00, 0x16, 0x00, 0x00, 0x00, 0xe8, 0x17, 0xfa, 0xff, 0xff, 0x83, 0xc4, 0x14, 0x83, 0xc8, 0xff, 0xe9, 0xdf, 0x00, 0x00, 0x00, 0x3b, 0xc7, 0x74, 0xdc, 0x53, 0x8d, 0x8d, 0xbc, 0xfe, 0xff, 0xff, 0x51, 0x50, 0xff, 0x15, 0xd4, 0x91, 0x4b, 0x00, 0x8b, 0xd8, 0x83, 0xfb, 0xff, 0x75, 0x45, 0xff, 0x15, 0xb8, 0x90, 0x4b, 0x00, 0x6a, 0x02, 0x5e, 0x3b, 0xc6, 0x72, 0x0f, 0x83, 0xf8, 0x03, 0x76, 0x2a, 0x83, 0xf8, 0x08, 0x74, 0x18, 0x83, 0xf8, 0x12, 0x74, 0x20, 0xe8, 0x47, 0x34, 0x00, 0x00, 0xc7, 0x00, 0x16, 0x00, 0x00, 0x00, 0x83, 0xc8, 0xff, 0xe9, 0x95, 0x00, 0x00, 0x00, 0xe8, 0x34, 0x34, 0x00, 0x00, 0xc7, 0x00, 0x0c, 0x00, 0x00, 0x00, 0xeb, 0xeb, 0xe8, 0x27, 0x34, 0x00, 0x00, 0x89, 0x30, 0xeb, 0xe2, 0x8b, 0x85, 0xbc, 0xfe, 0xff, 0xff, 0x83, 0xc0, 0x80, 0xf7, 0xd8, 0x1b, 0xc0, 0x23, 0x85, 0xbc, 0xfe, 0xff, 0xff, 0x89, 0x06, 0x8d, 0x85, 0xc0, 0xfe, 0xff, 0xff, 0x50, 0xe8, 0xd5, 0xfe, 0xff, 0xff, 0x89, 0x46, 0x08, 0x8d, 0x85, 0xc8, 0xfe, 0xff, 0xff, 0x50, 0x89, 0x56, 0x0c, 0xe8, 0xc3, 0xfe, 0xff, 0xff, 0x89, 0x46, 0x10, 0x8d, 0x85, 0xd0, 0xfe, 0xff, 0xff, 0x50, 0x89, 0x56, 0x14, 0xe8, 0xb1, 0xfe, 0xff, 0xff, 0x89, 0x46, 0x18, 0x8b, 0x85, 0xdc, 0xfe, 0xff, 0xff, 0x89, 0x46, 0x20, 0x8d, 0x85, 0xe8, 0xfe, 0xff, 0xff, 0x50, 0x89, 0x56, 0x1c, 0x68, 0x04, 0x01, 0x00, 0x00, 0x83, 0xc6, 0x24, 0x56, 0xe8, 0x1d, 0x7c, 0x00, 0x00, 0x83, 0xc4, 0x18, 0x85, 0xc0, 0x74, 0x0d, 0x57, 0x57, 0x57, 0x57, 0x57, 0xe8, 0x0b, 0xf8, 0xff, 0xff, 0x83, 0xc4, 0x14, 0x8b, 0xc3, 0x5b, 0x8b, 0x4d, 0xfc, 0x5f, 0x33, 0xcd, 0x5e, 0xe8, 0x74, 0x35, 0x00, 0x00, 0xc9, 0xc3 };
static intptr_t (*original_findfirst64i32)(const char*, _finddata64i32_t*);
static intptr_t override_findfirst64i32(const char* filename, _finddata64i32_t* finddata)
{
    LOG_FN_IN_DEBUG(
        encoding_sjis_to_utf8(filename),
        finddata);

    std::wstring wfilename = fixup_save_path(filename);
    _wfinddata64i32_t wfinddata{};
    intptr_t result = _wfindfirst64i32(wfilename.c_str(), &wfinddata);

    *finddata = {};
    finddata->attrib = wfinddata.attrib;
    finddata->time_create = wfinddata.time_create;
    finddata->time_access = wfinddata.time_access;
    finddata->time_write = wfinddata.time_write;
    finddata->size = wfinddata.size;

    // Filename is unused by app but let's copy a utf8 string there anyway
    std::string utf8_filename = encoding_utf16_to_utf8(wfinddata.name).string;
    memcpy(finddata->name, utf8_filename.c_str(), std::min(utf8_filename.size(), sizeof(finddata->name)));
    finddata->name[sizeof(finddata->name) - 1] = '\0';

    return LOG_FN_OUT_DEBUG(result);
}

void patch_t::apply()
{
    instance = this;

    const config_t& config = config_t::get_instance();
    registry_t& registry = registry_t::get_instance();

    if (get_registry_key_name() != nullptr && get_disp_registry_key_name() != nullptr)
    {
        HKEY hkey = nullptr;
        auto set_reg_string = [&](const std::string& key, const std::string& value, bool overwrite = false) {
            if (overwrite || !registry.value_exists(hkey, key))
            {
                registry.RegSetValueExA(
                    hkey,
                    key.c_str(),
                    0,
                    REG_SZ,
                    (const BYTE*)value.c_str(),
                    (DWORD)(value.size() + 1));
            }
        };
        auto set_reg_binary = [&](const std::string& key, std::span<const uint8_t> value) {
            if (!registry.value_exists(hkey, key))
            {
                registry.RegSetValueExA(
                    hkey,
                    key.c_str(),
                    0,
                    REG_BINARY,
                    (const BYTE*)value.data(),
                    (DWORD)value.size());
            }
        };
        auto set_reg_binary32 = [&](const std::string& key, uint32_t value) {
            set_reg_binary(key, std::span<const uint8_t>((const uint8_t*)&value, sizeof(value)));
        };
        auto set_reg_binary64 = [&](const std::string& key, uint64_t value) {
            set_reg_binary(key, std::span<const uint8_t>((const uint8_t*)&value, sizeof(value)));
        };
        auto set_reg_dword = [&](const std::string& key, DWORD value) {
            if (!registry.value_exists(hkey, key))
            {
                registry.RegSetValueExA(
                    hkey,
                    key.c_str(),
                    0,
                    REG_DWORD,
                    (const BYTE*)&value,
                    (DWORD)sizeof(value));
            }
        };

        registry.RegCreateKeyExA(
            HKEY_CURRENT_USER,
            get_registry_key_name(),
            0,
            nullptr,
            0,
            0,
            nullptr,
            &hkey,
            nullptr);
        std::u16string install_dir = util_t::get_exe_dir().u16string();
        set_reg_binary32("InstallType", 0x00000002);
        set_reg_string("InstallDir", encoding_utf16_to_sjis((const wchar_t*)install_dir.c_str()).string, true);
        set_reg_string("InstallSrc", "");
        set_reg_string("FontName", "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e");
        set_reg_string("SpecialFontName", "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e");
        set_reg_binary32("AutoMsg", 0x00000007);
        set_reg_binary32("AutoSkip", 0x00000000);
        set_reg_binary32("D3D.DisableTnL", 0x00000000);
        set_reg_binary32("D3D.Tex16", 0x00000000);
        set_reg_binary32("CursorHide", 0x00000000);
        set_reg_binary32("CursorTime", 0x00000000);
        set_reg_binary32("DeactivePlay", 0x00000001);
        set_reg_binary32("Dialog", 0x00000001);
        set_reg_binary32("DisableCursor", 0x00000000);
        set_reg_binary32("DisablePan", 0x00000000);
        set_reg_binary32("DisableQuick", 0x00000000);
        set_reg_binary32("DisplayMode", 0x00000000);
        set_reg_binary32("EffectSkip", 0x00000000);
        set_reg_binary32("FontEdge", 0x00000001);
        set_reg_binary32("LogAlpha", 0x00000009);
        set_reg_binary32("MsgAlpha", 0x00000009);
        set_reg_binary64("MsgPos", 0x0000021a00000000);
        set_reg_binary32("MsgSpeed", 0x00000002);
        set_reg_binary("Mute", std::span<const uint8_t>(std::vector<uint8_t>(0x60, 0).data(), 0x60));
        set_reg_binary32("RButtonMode", 0x00000000);
        set_reg_binary32("SelAuto", 0x00000000);
        set_reg_binary32("SelSkip", 0x00000000);
        set_reg_binary32("SimpleWindow", 0x00000000);
        set_reg_binary32("SkipIcon", 0x00000001);
        set_reg_binary32("SkipType", 0x00000001);
        set_reg_binary32("SysVoice", 0x00000000);
        set_reg_binary32("TextColor", 0x00000001);
        set_reg_binary32("UseDefaultFont", 0x00000000);
        set_reg_binary32("UseFilt", 0x00000001);
        set_reg_binary32("VoiceSkip", 0x00000000);
        set_reg_binary("Volume", std::span<const uint8_t>(std::vector<uint8_t>(0x60, 0).data(), 0x60));
        set_reg_binary64("WndPos", 0x0000000000000067);
        registry.RegCloseKey(hkey);

        registry.RegCreateKeyExA(
            HKEY_CURRENT_USER,
            get_disp_registry_key_name(),
            0,
            nullptr,
            0,
            0,
            nullptr,
            &hkey,
            nullptr);
        set_reg_dword("Adapter", 0x00000000);
        set_reg_dword("DisplayMode_Window", 0x00000000);
        set_reg_dword("Size_Full.Width", 0x00000780);
        set_reg_dword("Size_Full.Height", 0x00000438);
        set_reg_dword("Size_Window.Width", 0x00000500);
        set_reg_dword("Size_Window.Height", 0x000002d0);
        set_reg_dword("FullScreen", 0x00000000);
        set_reg_dword("BackBuffer.Width", 0x00000800);
        set_reg_dword("BackBuffer.Height", 0x00000800);
        set_reg_dword("KeepAspectRatio", 0x00000000);
        set_reg_dword("VSync", 0x00000001);
        set_reg_dword("UnDivideTexture", 0x00000000);
        set_reg_dword("DisableDialog", 0x00000001);
        set_reg_dword("UseCV", 0x00000000);
        set_reg_dword("JoyPad", 0x00000000);
        registry.RegCloseKey(hkey);
    }

    patch_t::patch_string_references(get_app_name_addr(), config.app_name.c_str());
    patch_t::patch_string_references(get_config_menu_sample_text_addr(), config.menu_sample_text.c_str());
    patch_t::patch_string_references(get_config_menu_sample_text_name_addr(), config.menu_sample_text_name.c_str());

    HOOK(MessageBoxA);
    HOOK(CreateFontIndirectA);
    HOOK(GetTextMetricsA);
    HOOK(RegisterClassExA);
    HOOK(CreateWindowExA);
    HOOK(DialogBoxParamA);
    HOOK(SendDlgItemMessageA);
    HOOK(CreateMutexA);
    HOOK(FindWindowA);
    HOOK(SetWindowTextA);
    HOOK(MultiByteToWideChar);
    HOOK(WideCharToMultiByte);
    HOOK(LoadStringA);
    HOOK(CreateFileA);
    HOOK(CreateDirectoryA);
    HOOK(GetSystemDefaultLCID);
    HOOK(GetGlyphOutlineA);
    HOOK(RegCreateKeyExA);
    HOOK(RegOpenKeyExA);
    HOOK(RegCloseKey);
    HOOK(RegSetValueExA);
    HOOK(RegQueryValueExA);
    HOOK_BY_DEFINITION(operator_new);
    HOOK_BY_DEFINITION(findfirst64i32);
}

void* patch_t::get_app_name_addr() const
{
    return nullptr;
}

void* patch_t::get_config_menu_sample_text_addr() const
{
    return nullptr;
}

void* patch_t::get_config_menu_sample_text_name_addr() const
{
    return nullptr;
}

const char* patch_t::get_registry_key_name() const
{
    return nullptr;
}

const char* patch_t::get_disp_registry_key_name() const
{
    return nullptr;
}

patch_t* patch_t::get_instance()
{
    return instance;
}

void patch_t::set_dll_hmodule(HMODULE hmod)
{
    dll_hmodule = hmod;
}

HMODULE patch_t::get_dll_hmodule()
{
    return dll_hmodule;
}

bool patch_t::get_section_info(const char* section_name, std::span<uint8_t>& section_data)
{
    uint8_t* base_addr = (uint8_t*)GetModuleHandleW(NULL);
    if (base_addr == 0)
    {
        return false;
    }

    auto dos_header = (IMAGE_DOS_HEADER*)base_addr;
    auto nt_headers = (IMAGE_NT_HEADERS32*)(base_addr + dos_header->e_lfanew);

    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt_headers);
    for (WORD i = 0; i < nt_headers->FileHeader.NumberOfSections; i++, section++)
    {
        if (strncmp((char*)section->Name, section_name, 8) == 0)
        {
            section_data = std::span<uint8_t>(
                base_addr + section->VirtualAddress,
                section->Misc.VirtualSize);
            LOG_INFO(
                "Section %s is at [0x%p, 0x%p)",
                section_name,
                section_data.data(),
                section_data.data() + section_data.size());
            return true;
        }
    }
    return false;
}

uint32_t patch_t::set_virtual_protect(const char* section_name, uint32_t new_protect)
{
    std::span<uint8_t> section_data;
    if (!get_section_info(section_name, section_data))
    {
        util_t::fatal_error(std::string("Failed to get section info for ") + section_name);
    }

    DWORD old_protect;
    if (!VirtualProtect(section_data.data(), section_data.size(), new_protect, &old_protect))
    {
        util_t::fatal_error("VirtualProtect failed");
    }

    LOG_INFO("VirtualProtect: %s 0x%p -> 0x%p", section_name, old_protect, new_protect);
    return old_protect;
}

void patch_t::register_patch(const std::string& patch_name, patch_t* patch)
{
    patches[patch_name] = patch;
}

patch_t* patch_t::get_patch(const std::string& patch_name)
{
    auto it = patches.find(patch_name);
    if (it != patches.end()) {
        return it->second;
    }
    return nullptr;
}

void patch_t::hook(const char* name, void* original, void* detour)
{
    if (DetourAttach((void**)original, detour) != NO_ERROR)
    {
        util_t::fatal_error(std::string("Failed to hook ") + name);
    }
    LOG_INFO("Hooked %s 0x%p -> 0x%p", name, *(void**)original, detour);
}

void patch_t::hook_by_definition(const char* name, void* original, void* detour, std::span<const uint8_t> definition)
{
    std::span<uint8_t> text_section_data;
    if (!patch_t::get_section_info(".text", text_section_data))
    {
        util_t::fatal_error("Failed to get .text section info");
    }

    std::string_view text_section((const char*)text_section_data.data(), text_section_data.size());
    std::string_view def((const char*)definition.data(), definition.size());
    size_t idx = text_section.find(def);
    if (idx == std::string_view::npos)
    {
        util_t::fatal_error(std::string("Failed to find ") + name + " in .text section");
    }
    size_t idx2 = text_section.find(def, idx + 1);
    if (idx2 != std::string_view::npos)
    {
        util_t::fatal_error(std::string("Found multiple matches for ") + name + " in .text section");
    }

    *(uint8_t**)original = (uint8_t*)text_section_data.data() + idx;
    LOG_INFO("Found %s definition at 0x%p", name, *(uint8_t**)original);
    hook(name, original, detour);
}

void patch_t::hook_mid(const char* name, void** continue_addr, size_t original_size, void* detour, void* ret_to)
{
    auto jmp_offset = [](void* from, void* to) {
        return (uint32_t)((uint8_t*)to - ((uint8_t*)from + 5));
    };

    if (original_size < 5)
    {
        util_t::fatal_error(std::string("Original function size is too small to hook: ") + name);
    }

    uint8_t* original_bytes = (uint8_t*)*continue_addr;
    uint32_t original_to_detour = jmp_offset(*continue_addr, detour);
    original_bytes[0] = 0xE9; // jmp
    memcpy(original_bytes + 1, &original_to_detour, sizeof(original_to_detour));
    memset(original_bytes + 5, 0x90, original_size - 5); // nop

    if (ret_to == nullptr)
    {
        *continue_addr = original_bytes + original_size;
    }
    else
    {
        *continue_addr = ret_to;
    }
    LOG_INFO("Hooked %s 0x%p -> 0x%p", name, *continue_addr, detour);
}

void patch_t::patch_string_references(const void* original, const char* new_string)
{
    if (original == nullptr)
    {
        LOG_INFO("Skipping unsupported patch");
        return;
    }

    std::span<uint8_t> text_section_data;
    if (!patch_t::get_section_info(".text", text_section_data))
    {
        util_t::fatal_error("Failed to get .text section info");
    }

    std::string_view text_section((const char*)text_section_data.data(), text_section_data.size());
    std::string_view original_str((const char*)&original, sizeof(original));

    while (true)
    {
        size_t idx = text_section.find(original_str);
        if (idx == std::string_view::npos)
        {
            break;
        }

        void** ptr = (void**)(text_section.data() + idx);
        *ptr = (void*)new_string;
        LOG_INFO("Patched string reference at 0x%p: 0x%p -> 0x%p", ptr, original, new_string);

        text_section.remove_prefix(idx + sizeof(original));
    }
}

void patch_t::patch_bytes(std::span<const byte_patch_t> patches)
{
    for (const byte_patch_t& patch : patches)
    {
        uint32_t addr = patch.addr;
        if (*(uint8_t*)addr != patch.original)
        {
            char hex[16];
            snprintf(hex, sizeof(hex), "0x%08X", addr);
            util_t::fatal_error(std::string("Byte patch mismatch at ") + hex);
        }
        *(uint8_t*)addr = patch.replacement;
    }
}
