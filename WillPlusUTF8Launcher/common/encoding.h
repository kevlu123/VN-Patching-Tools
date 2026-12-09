#pragma once
#include <stdint.h>
#include <string>
#include <string_view>
#include <functional>

#define CP_SHIFTJIS 932
#define CP_LATIN 1252

template <typename CharT>
struct basic_string_or_atom_t
{
    std::basic_string<CharT> string;
    const CharT* atom = nullptr;
    bool is_atom = false;

    const CharT* pointer() const
    {
        return is_atom ? atom : string.data();
    }

    static basic_string_or_atom_t from_string(std::basic_string<CharT> str)
    {
        return basic_string_or_atom_t{ std::move(str), nullptr, false };
    }

    static basic_string_or_atom_t from_atom(const CharT* ptr)
    {
        return basic_string_or_atom_t{ {}, ptr, true };
    }

    static basic_string_or_atom_t from_pointer(const CharT* ptr, size_t len = (size_t)-1)
    {
        if (pointer_is_atom(ptr))
        {
            return from_atom(ptr);
        }
        else if (len == (size_t)-1)
        {
            return from_string(std::basic_string<CharT>(ptr));
        }
        else
        {
            return from_string(std::basic_string<CharT>(ptr, len));
        }
    }

    static basic_string_or_atom_t empty()
    {
        return from_string({});
    }

    static bool pointer_is_atom(const CharT* ptr)
    {
        return (intptr_t)ptr < 0x10000;
    }
};

using string_or_atom_t = basic_string_or_atom_t<char>;
using wstring_or_atom_t = basic_string_or_atom_t<wchar_t>;

uint32_t encoding_filter_codepage(uint32_t codepage);

wstring_or_atom_t encoding_sjis_to_utf16(const char* sjis, size_t len = (size_t)-1);
string_or_atom_t encoding_utf16_to_sjis(const wchar_t* utf16, size_t len = (size_t)-1);
wstring_or_atom_t encoding_utf8_to_utf16(const char* utf8, size_t len = (size_t)-1);
string_or_atom_t encoding_utf16_to_utf8(const wchar_t* utf16, size_t len = (size_t)-1);
string_or_atom_t encoding_sjis_to_utf8(const char* sjis, size_t len = (size_t)-1);
string_or_atom_t encoding_utf8_to_sjis(const char* utf8, size_t len = (size_t)-1);

bool encoding_is_char_utf8(uint32_t c);
uint32_t encoding_get_utf8_char_len(const char* p);
uint32_t encoding_get_utf8_char(const char* p);
uint32_t encoding_get_utf8_codepoint(uint32_t c);
std::string encoding_utf8_to_lowercase(const char* utf8, size_t len = (size_t)-1);
void encoding_utf8_iter(const char* utf8, size_t len, std::function<void(const char* p)> callback);
