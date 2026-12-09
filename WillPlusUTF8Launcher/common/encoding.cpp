#include "encoding.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

static wstring_or_atom_t narrow_to_wide(uint32_t codepage, const char* str, size_t len = (size_t)-1)
{
    if (string_or_atom_t::pointer_is_atom(str))
    {
        return wstring_or_atom_t::from_atom((const wchar_t*)str);
    }

    int out_len = MultiByteToWideChar(codepage, 0, str, (int)len, NULL, 0);
    if (len == (size_t)-1)
    {
        // Exclude null terminator
        out_len--;
    }
    if (out_len == 0)
    {
        return wstring_or_atom_t::empty();
    }

    std::wstring wstr(out_len, 0);
    MultiByteToWideChar(codepage, 0, str, (int)len, wstr.data(), out_len);
    return wstring_or_atom_t::from_string(std::move(wstr));
}

static string_or_atom_t wide_to_narrow(uint32_t codepage, const wchar_t* wstr, size_t len = (size_t)-1)
{
    if (wstring_or_atom_t::pointer_is_atom(wstr))
    {
        return string_or_atom_t::from_atom((const char*)wstr);
    }

    int out_len = WideCharToMultiByte(codepage, 0, wstr, (int)len, NULL, 0, NULL, NULL);
    if (len == (size_t)-1)
    {
        // Exclude null terminator
        out_len--;
    }
    if (out_len == 0)
    {
        return string_or_atom_t::empty();
    }

    std::string str(out_len, 0);
    WideCharToMultiByte(codepage, 0, wstr, (int)len, str.data(), out_len, NULL, NULL);
    return string_or_atom_t::from_string(std::move(str));
}

uint32_t encoding_filter_codepage(uint32_t codepage)
{
    switch (codepage)
    {
    case CP_ACP:
    case CP_THREAD_ACP:
    case CP_OEMCP:
        return CP_SHIFTJIS;
    default:
        return codepage;
    }
}

wstring_or_atom_t encoding_sjis_to_utf16(const char* sjis, size_t len)
{
    return narrow_to_wide(CP_SHIFTJIS, sjis, len);
}

string_or_atom_t encoding_utf16_to_sjis(const wchar_t* utf16, size_t len)
{
    return wide_to_narrow(CP_SHIFTJIS, utf16, len);
}

wstring_or_atom_t encoding_utf8_to_utf16(const char* utf8, size_t len)
{
    return narrow_to_wide(CP_UTF8, utf8, len);
}

string_or_atom_t encoding_utf16_to_utf8(const wchar_t* utf16, size_t len)
{
    return wide_to_narrow(CP_UTF8, utf16, len);
}

string_or_atom_t encoding_sjis_to_utf8(const char* sjis, size_t len)
{
    wstring_or_atom_t utf16 = encoding_sjis_to_utf16(sjis, len);
    return encoding_utf16_to_utf8(utf16.pointer(), utf16.string.size());
}

string_or_atom_t encoding_utf8_to_sjis(const char* utf8, size_t len)
{
    wstring_or_atom_t utf16 = encoding_utf8_to_utf16(utf8, len);
    return encoding_utf16_to_sjis(utf16.pointer(), utf16.string.size());
}

bool encoding_is_char_utf8(uint32_t c)
{
    c &= 0xFF;
    if (c < 0x80) return true; // 1-byte UTF-8
    else if ((c >> 5) == 0x6) return true; // 2-byte UTF-8
    else if ((c >> 4) == 0xE) return true; // 3-byte UTF-8
    else if ((c >> 3) == 0x1E) return true; // 4-byte UTF-8
    else return false; // Invalid UTF-8
}

uint32_t encoding_get_utf8_char_len(const char* p)
{
    if (!p) return 0;
    unsigned char c = static_cast<unsigned char>(*p);
    if (c < 0x80) return 1; // 1-byte UTF-8
    else if ((c >> 5) == 0x6) return 2; // 2-byte UTF-8
    else if ((c >> 4) == 0xE) return 3; // 3-byte UTF-8
    else if ((c >> 3) == 0x1E) return 4; // 4-byte UTF-8
    else return 1; // Invalid UTF-8, treat as 1 byte
}

uint32_t encoding_get_utf8_char(const char* p)
{
    int len = encoding_get_utf8_char_len(p);
    uint32_t c = 0;
    for (int i = 0; i < len; ++i)
    {
        c |= static_cast<unsigned char>(p[i]) << (8 * i);
    }
    return c;
}

uint32_t encoding_get_utf8_codepoint(uint32_t c)
{
    if (!encoding_is_char_utf8(c))
    {
        return 0xFFFD;
    }

    uint8_t b1 = c & 0xFF;
    uint8_t b2 = (c >> 8) & 0xFF;
    uint8_t b3 = (c >> 16) & 0xFF;
    uint8_t b4 = (c >> 24) & 0xFF;
    switch (encoding_get_utf8_char_len((const char*)&c))
    {
    case 1:
        return b1;
    case 2:
        return ((b1 & 0x1F) << 6) | (b2 & 0x3F);
    case 3:
        return ((b1 & 0x0F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
    case 4:
        return ((b1 & 0x07) << 18) | ((b2 & 0x3F) << 12) | ((b3 & 0x3F) << 6) | (b4 & 0x3F);
    default:
        return 0xFFFD;
    }
}

std::string encoding_utf8_to_lowercase(const char* utf8, size_t len)
{
    if (len == 0)
    {
        return {};
    }

    std::wstring utf16 = encoding_utf8_to_utf16(utf8, len).string;
    
    int mapped_len = LCMapStringEx(
        LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, 
        utf16.data(), utf16.size(), 
        nullptr, 0, 
        nullptr, nullptr, 0
    );
    if (mapped_len <= 0)
    {
        return {};
    }
    
    std::wstring utf16_lower(mapped_len, 0);
    LCMapStringEx(
        LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, 
        utf16.data(), utf16.size(), 
        utf16_lower.data(), mapped_len, 
        nullptr, nullptr, 0
    );

    return encoding_utf16_to_utf8(utf16_lower.data(), utf16_lower.size()).string;
}

void encoding_utf8_iter(const char* utf8, size_t len, std::function<void(const char* p)> callback)
{
    size_t i = 0;
    while (i < len)
    {
        const char* p = utf8 + i;
        uint32_t char_len = encoding_get_utf8_char_len(p);
        char buffer[5]{};
        memcpy(buffer, p, char_len);
        if (i + char_len > len)
        {
            break;
        }
        callback(buffer);
        i += char_len;
    }
}
