#pragma once
#include <stdint.h>
#include <stddef.h>
#include <optional>
#include <atomic>
#include <intrin.h>
#include "encoding.h"

enum class log_level_t
{
    trace = 0,
    debug,
    info,
    warn,
    error,
    none,
};

extern std::atomic<log_level_t> _current_log_level;

void log_init();
void log_set_log_level(log_level_t level);
void log_basic(log_level_t level, const char* fmt, ...);

void _log(log_level_t level, const void* ret_addr, const void* sp, const char* func_name, const char* fmt, ...);
void _log_bytes(log_level_t level, const void* ret_addr, const void* sp, const char* func_name, const void* data, size_t len);

template <typename T>
void _log_format_value(std::ostringstream& oss, T&& value)
{
    using DecayT = std::decay_t<T>;
    using NoRefT = std::remove_reference_t<T>;
    if constexpr (std::is_same_v<string_or_atom_t, DecayT>)
    {
        if (value.pointer() == nullptr)
        {
            oss << "NULL";
        }
        else if (value.is_atom)
        {
            oss << "<0x"
                << std::hex
                << std::setw(4)
                << std::setfill('0')
                << (uintptr_t)value.pointer()
                << std::dec
                << ">";
        }
        else
        {
            oss << "\"" << value.string << "\"";
        }
    }
    else if constexpr (std::is_same_v<const LOGFONTA*, NoRefT>)
    {
        if (value == nullptr)
        {
            oss << "<null>";
        }
        else
        {
            oss << "LOGFONTA{ lfHeight=" << value->lfHeight
                << ", lfWidth=" << value->lfWidth
                << ", lfEscapement=" << value->lfEscapement
                << ", lfOrientation=" << value->lfOrientation
                << ", lfWeight=" << value->lfWeight
                << ", lfItalic=" << (int)value->lfItalic
                << ", lfUnderline=" << (int)value->lfUnderline
                << ", lfStrikeOut=" << (int)value->lfStrikeOut
                << ", lfCharSet=" << (int)value->lfCharSet
                << ", lfOutPrecision=" << (int)value->lfOutPrecision
                << ", lfClipPrecision=" << (int)value->lfClipPrecision
                << ", lfQuality=" << (int)value->lfQuality
                << ", lfPitchAndFamily=" << (int)value->lfPitchAndFamily
                << ", lfFaceName=\"" << value->lfFaceName
                << "\" }";
        }
    }
    else if constexpr (std::is_same_v<const GLYPHMETRICS*, DecayT>)
    {
        if (value == nullptr)
        {
            oss << "NULL";
        }
        else
        {
            oss << "GLYPHMETRICS{ gmBlackBoxX=" << value->gmBlackBoxX
                << ", gmBlackBoxY=" << value->gmBlackBoxY
                << ", gmptGlyphOrigin=(" << value->gmptGlyphOrigin.x << "," << value->gmptGlyphOrigin.y << ")"
                << ", gmCellIncX=" << value->gmCellIncX
                << ", gmCellIncY=" << value->gmCellIncY
                << " }";
        }
    }
    else if constexpr (std::is_same_v<const WNDCLASSEXA*, DecayT>)
    {
        if (value == nullptr)
        {
            oss << "NULL";
        }
        else
        {
            oss << "WNDCLASSEXA{ style=" << value->style
                << ", lpfnWndProc=" << (void*)value->lpfnWndProc
                << ", cbClsExtra=" << value->cbClsExtra
                << ", cbWndExtra=" << value->cbWndExtra
                << ", hInstance=" << (void*)value->hInstance
                << ", hIcon=" << (void*)value->hIcon
                << ", hCursor=" << (void*)value->hCursor
                << ", hbrBackground=" << (void*)value->hbrBackground
                << ", lpszMenuName=\"" << encoding_sjis_to_utf8(value->lpszMenuName).string
                << "\", lpszClassName=\"" << encoding_sjis_to_utf8(value->lpszClassName).string
                << "\" }";
        }
    }
    else if constexpr (std::is_pointer_v<DecayT>)
    {
        if (value == nullptr)
        {
            oss << "NULL";
        }
        else
        {
            oss << "<0x"
                << std::hex
                << std::setw(8)
                << std::setfill('0')
                << (uintptr_t)value
                << std::dec
                << ">";
        }
    }
    else
    {
        oss << std::forward<T>(value);
    }
}

template <typename... Args> 
std::string _log_format_params(Args&&... args) {
    std::ostringstream oss;
    oss << std::boolalpha;

    bool first = true;
    auto format_with_comma = [&](auto&& arg)
    {
        if (!first)
        {
            oss << ", ";
        }
        first = false;
        _log_format_value(oss, std::forward<decltype(arg)>(arg));
    };

    (format_with_comma(std::forward<Args>(args)), ...);

    return oss.str();
}

template <typename... Args>
void _log_fn_in(
    log_level_t level,
    const void* ret_addr,
    const void* sp,
    const char* func_name,
    Args&&... args)
{
    if (level >= _current_log_level)
    {
        std::string args_str = _log_format_params(std::forward<Args>(args)...);
        _log(level, ret_addr, sp, func_name, "-> (%s)", args_str.c_str());
    }
}

template <typename Ret, typename... ExtraRet>
decltype(auto) _log_fn_out(
    log_level_t level,
    const void* ret_addr,
    const void* sp,
    const char* func_name,
    Ret&& ret,
    ExtraRet&&... extra_ret)
{
    if (level >= _current_log_level)
    {
        std::string args_str = _log_format_params(std::forward<Ret>(ret), std::forward<ExtraRet>(extra_ret)...);
        _log(level, ret_addr, sp, func_name, "<- (%s)", args_str.c_str());
    }
    return std::forward<Ret>(ret);
}

#define LOG(level, fmt, ...)    (_log(level, _ReturnAddress(), _AddressOfReturnAddress(), __func__, fmt, __VA_ARGS__))
#define LOG_TRACE(fmt, ...)     LOG(log_level_t::trace, fmt, __VA_ARGS__)
#define LOG_DEBUG(fmt, ...)     LOG(log_level_t::debug, fmt, __VA_ARGS__)
#define LOG_INFO(fmt, ...)      LOG(log_level_t::info, fmt, __VA_ARGS__)
#define LOG_WARN(fmt, ...)      LOG(log_level_t::warn, fmt, __VA_ARGS__)
#define LOG_ERROR(fmt, ...)     LOG(log_level_t::error, fmt, __VA_ARGS__)

#define LOG_BYTES(level, data, size)    (_log_bytes(level, _ReturnAddress(), _AddressOfReturnAddress(), __func__, data, size))
#define LOG_BYTES_TRACE(data, size)     LOG_BYTES(log_level_t::trace, data, size)
#define LOG_BYTES_DEBUG(data, size)     LOG_BYTES(log_level_t::debug, data, size)
#define LOG_BYTES_INFO(data, size)      LOG_BYTES(log_level_t::info, data, size)
#define LOG_BYTES_WARN(data, size)      LOG_BYTES(log_level_t::warn, data, size)
#define LOG_BYTES_ERROR(data, size)     LOG_BYTES(log_level_t::error, data, size)

#define LOG_FN_IN(level, ...)   (_log_fn_in(level, _ReturnAddress(), _AddressOfReturnAddress(), __func__, __VA_ARGS__))
#define LOG_FN_IN_TRACE(...)    LOG_FN_IN(log_level_t::trace, __VA_ARGS__)
#define LOG_FN_IN_DEBUG(...)    LOG_FN_IN(log_level_t::debug, __VA_ARGS__)
#define LOG_FN_IN_INFO(...)     LOG_FN_IN(log_level_t::info, __VA_ARGS__)
#define LOG_FN_IN_WARN(...)     LOG_FN_IN(log_level_t::warn, __VA_ARGS__)
#define LOG_FN_IN_ERROR(...)    LOG_FN_IN(log_level_t::error, __VA_ARGS__)

#define LOG_FN_OUT(level, ...)  (_log_fn_out(level, _ReturnAddress(), _AddressOfReturnAddress(), __func__, __VA_ARGS__))
#define LOG_FN_OUT_TRACE(...)   LOG_FN_OUT(log_level_t::trace, __VA_ARGS__)
#define LOG_FN_OUT_DEBUG(...)   LOG_FN_OUT(log_level_t::debug, __VA_ARGS__)
#define LOG_FN_OUT_INFO(...)    LOG_FN_OUT(log_level_t::info, __VA_ARGS__)
#define LOG_FN_OUT_WARN(...)    LOG_FN_OUT(log_level_t::warn, __VA_ARGS__)
#define LOG_FN_OUT_ERROR(...)   LOG_FN_OUT(log_level_t::error, __VA_ARGS__)
