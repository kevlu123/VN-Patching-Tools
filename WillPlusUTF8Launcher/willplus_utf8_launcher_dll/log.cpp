#include "pch.h"
#include "log.h"
#include "config.h"

#define COLOUR_RESET    "\033[0m"
#define COLOUR_GREY     "\033[1;30m"
#define COLOUR_CYAN     "\033[0;36m"
#define COLOUR_GREEN    "\033[0;32m"
#define COLOUR_YELLOW   "\033[0;33m"
#define COLOUR_RED      "\033[0;31m"

std::atomic<log_level_t> _current_log_level = log_level_t::debug;
static std::ofstream log_file;
static std::recursive_mutex log_mutex;
static bool console_enabled = false;

void log_init()
{
    const config_t& config = config_t::get_instance();
    if (config.enable_log_file)
    {
        log_file.open("willplus_utf8_launcher.log");
    }

    if (config.enable_console)
    {
        AllocConsole();
        (void)freopen("CONOUT$", "wb", stdout);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode;
        if (GetConsoleMode(hOut, &mode))
        {
            mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, mode);
        }
        console_enabled = true;
    }

    log_set_log_level((log_level_t)config.log_level);
}

void log_set_log_level(log_level_t level)
{
    if (level < log_level_t::trace || level > log_level_t::error)
    {
        LOG_ERROR("Invalid log level: %d", (int)level);
        return;
    }
    _current_log_level = level;
}

void _logv(
    log_level_t level,
    const void* ret_addr,
    const void* sp,
    const char* func_name,
    const char* fmt,
    va_list args)
{
    if (level < _current_log_level)
    {
        return;
    }

    const char* level_str = "???";
    const char* colour_str = COLOUR_RESET;
    switch (level)
    {
    case log_level_t::trace: level_str = "TRACE"; colour_str = COLOUR_GREY;   break;
    case log_level_t::debug: level_str = "DEBUG"; colour_str = COLOUR_CYAN;   break;
    case log_level_t::info:  level_str = "INFO "; colour_str = COLOUR_GREEN;  break;
    case log_level_t::warn:  level_str = "WARN "; colour_str = COLOUR_YELLOW; break;
    case log_level_t::error: level_str = "ERROR"; colour_str = COLOUR_RED;    break;
    }

    thread_local char buffer[1024];
    char* p = buffer;
    int space = sizeof(buffer);
    int len = snprintf(p, space, "[ret:0x%p sp:0x%p] %s %s: ", ret_addr, sp, level_str, func_name);
    if (len >= 0 && len < space)
    {
        p += len;
        space -= len;
        vsnprintf(p, space, fmt, args);
    }
    buffer[sizeof(buffer) - 1] = '\0';

    std::lock_guard<std::recursive_mutex> lock(log_mutex);
    if (log_file.is_open())
    {
        log_file << buffer << std::endl;
        log_file.flush();
    }
    if (console_enabled)
    {
        std::cout << colour_str << buffer << COLOUR_RESET << std::endl;
    }
}

void log_basic(log_level_t level, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    _logv(level, 0, 0, "<none>", fmt, args);
    va_end(args);
}

void _log(
    log_level_t level,
    const void* ret_addr,
    const void* sp,
    const char* func_name,
    const char* fmt,
    ...)
{
    va_list args;
    va_start(args, fmt);
    _logv(level, ret_addr, sp, func_name, fmt, args);
    va_end(args);
}

void _log_bytes(
    log_level_t level,
    const void* ret_addr,
    const void* sp,
    const char* func_name,
    const void* data,
    size_t len)
{
    if (level < _current_log_level)
    {
        return;
    }

    std::ostringstream oss;
    for (size_t i = 0; i < len; i++)
    {
        if (i % 16 == 0)
        {
            oss << "\n                                     ";
        }
        oss << std::hex << std::setw(2) << std::setfill('0') << (int)(unsigned char)((const char*)data)[i] << " ";
    }

    _log(level, ret_addr, sp, func_name, "[%zu]:%s", len, oss.str().c_str());
}
