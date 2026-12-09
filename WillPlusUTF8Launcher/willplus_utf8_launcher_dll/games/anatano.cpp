#include "pch.h"
#include "patch.h"
#include "config.h"

static const char log_ismbclegal_func[] = "override_ismbclegal";
static const char log_ismbclegal_in_fmt[] = "override_ismbclegal -> (%08X)";
static const char log_ismbclegal_out_fmt[] = "override_ismbclegal <- (%d)";
static const char log_ismbclegal_caller_is_render_text_fmt[] = "override_ismbclegal caller_is_render_text %08X";
static const char log_ismbclegal_caller_is_split_lines_and_render_text_fmt[] = "override_ismbclegal caller_is_split_lines_and_render_text %s";
static auto original_ismbclegal = (int(__cdecl *)(unsigned int))0x004853ba;
__declspec(naked) static int __cdecl override_ismbclegal(unsigned int c)
{
    _asm
    {
        // Log entry
        mov ecx, dword ptr [esp]
        push [esp + 0x4] // push c
        lea eax, log_ismbclegal_in_fmt
        push eax
        lea eax, log_ismbclegal_func
        push eax
        push esp
        push ecx // ret_addr
        push 1 // log_level_t::debug
        call _log
        add esp, 0x18

        // Choose override based on caller.
        // These overrides reach into the caller's stack frame and registers
        // to override character iteration logic for UTF-8 instead of SJIS.
        cmp dword ptr [esp], 0x00415C4E
        je caller_is_render_text
        cmp dword ptr [esp], 0x004152a2
        je caller_is_split_lines_and_render_text
        call original_ismbclegal

        // Log return
        mov ecx, dword ptr [esp]
        push eax
        push eax
        lea eax, log_ismbclegal_out_fmt
        push eax
        lea eax, log_ismbclegal_func
        push eax
        push esp
        push ecx // ret_addr
        push 1 // log_level_t::debug
        call _log
        add esp, 0x18
        pop eax
        ret

    caller_is_render_text:
        // Make the caller iterate over UTF-8 characters instead of using
        // _ismbclegal to iterate.
        lea eax, dword ptr [edi + ebp]
        push eax
        call encoding_get_utf8_char_len
        mov dword ptr [esp + 0x38], eax // Set bytes consumed in caller's stack frame
        call encoding_get_utf8_char
        mov dword ptr [esp + 0x3C], eax // Set UTF-8 char in caller's stack frame
        mov esi, eax // The caller also stores the current char in esi
        add esp, 0x4

        // Log
        lea eax, log_ismbclegal_caller_is_render_text_fmt
        push esi
        push eax
        push 1 // log_level_t::debug
        call log_basic
        add esp, 0xC

        mov eax, 1
        ret

    caller_is_split_lines_and_render_text:
        // Increment esi and edi by the length of the UTF-8 character minus 1.
        // When we return 1 from this function, the caller will further
        // increment them by 1.
        push esi
        call encoding_get_utf8_char_len
        add esp, 0x4
        dec eax
        add esi, eax
        add edi, eax

        // Log
        lea eax, log_ismbclegal_caller_is_split_lines_and_render_text_fmt
        push esi
        push eax
        push 1 // log_level_t::debug
        call log_basic
        add esp, 0xC

        mov eax, 1
        ret
    }
}

// The original logic for calculating the x position of characters is directly
// related to the characters' byte length. In SJIS encoding, this means ASCII
// characters (and a few others) are one unit wide, while all others are two
// units wide, where a unit is typically 9-14px. This doesn't work for
// UTF-8 so there are lots of horrible hacks to incrementally track the x position
// as it draws each character. This function defines the width of UTF-8
// characters to be used by those pieces of code.
static int get_utf8_char_draw_width(uint32_t utf8_char)
{
    uint32_t codepoint = encoding_get_utf8_codepoint(utf8_char);
    // Naive char width calculation
    if (codepoint >= 0x2E80 // Probably CJK
        || codepoint == 0x2015 // Horizontal bar
        || codepoint == 0x2026 // Horizontal ellipsis
    )
    {
        return 2;
    }
    return 1;
}
static int get_utf8_char_draw_width(const char* utf8_char)
{
    return get_utf8_char_draw_width(encoding_get_utf8_char(utf8_char));
}

// Truncate a string to 32 bytes on a character boundary.
// This hook implements it for UTF-8 instead of SJIS.
static auto original_mbcs_safe_trunc = (void(*)())0x00432020;
static void override_mbcs_safe_trunc_cdecl(char* s)
{
    LOG_INFO(s);
    size_t i = 0;
    while (true)
    {
        if (s[i] == 0)
        {
            return;
        }
        size_t char_len = encoding_get_utf8_char_len(&s[i]);
        if (i + char_len > 32)
        {
            s[i] = 0;
            return;
        }
        i += char_len;
    }
}
__declspec(naked) static void override_mbcs_safe_trunc()
{
    __asm
    {
        push eax
        call override_mbcs_safe_trunc_cdecl
        add esp, 0x4
        ret
    }
}

static auto original_render_text_parent = (int(*)(const char*, int, int, int, int, int, int, int, int, int, int, int))0x00436690;
static int override_render_text_parent(const char* text, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9, int a10, int a11, int a12)
{
    LOG_FN_IN_INFO(
        string_or_atom_t::from_string(text),
        a2,
        a3,
        a4,
        a5,
        a6,
        a7,
        a8,
        a9,
        a10,
        a11,
        a12);
    LOG_BYTES_DEBUG(text, strlen(text));
    int ret = original_render_text_parent(text, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
    return LOG_FN_OUT_INFO(ret);
}

static auto original_split_lines_and_render_text = (int(*)(int, int))0x004147d0;
static int override_split_lines_and_render_text(int a1, int a2)
{
    LOG_FN_IN_DEBUG(a1, a2);
    int ret = original_split_lines_and_render_text(a1, a2);
    return LOG_FN_OUT_DEBUG(ret);
}

static int get_text_width(const char* text, int len)
{
    int width = 0;
    encoding_utf8_iter(text, len, [&](const char* p) {
        width += get_utf8_char_draw_width(p);
    });
    return width;
}

static auto original_chunk_and_render_text = (int(*)(const char*, int, int, int, int, int, int, int, int, int))0x00436960;
static int override_chunk_and_render_text(const char* text, int a2, int a3, int x, int a5, int a6, int a7, int a8, int a9, int a10)
{
    LOG_FN_IN_INFO(
        string_or_atom_t::from_string(text),
        a2,
        a3,
        x,
        a5,
        a6,
        a7,
        a8,
        a9,
        a10);
    LOG_BYTES_DEBUG(text, strlen(text));
    static std::optional<int> prev_x;
    int ret;
    if (_ReturnAddress() == (void*)0x00415660)
    {
        const double* char_width = (const double*)0x004d6b68;
        static int cur_x = 0;
        if (!prev_x.has_value() || x <= prev_x)
        {
            cur_x = x;
        }
        LOG_DEBUG("cur_x=%d prev_x=%d x=%d w=%f", cur_x, prev_x.value_or(-1), x, *char_width);
        ret = original_chunk_and_render_text(text, a2, a3, cur_x, a5, a6, a7, a8, a9, a10);
        cur_x += get_text_width(text, strlen(text)) * (int)*char_width;
        prev_x = x;
    }
    else
    {
        LOG_DEBUG("Calling original chunk_and_render_text");
        ret = original_chunk_and_render_text(text, a2, a3, x, a5, a6, a7, a8, a9, a10);
    }
    return LOG_FN_OUT_INFO(ret);
}

static auto continue_chunk_and_render_text_incr_x = (void*)0x00436bf0;
static int override_chunk_and_render_text_incr_x_cdecl(const char* text, int original_len, int char_width)
{
    LOG_FN_IN_DEBUG(
        string_or_atom_t::from_string(text),
        original_len,
        char_width);
    int ret = get_text_width(text, original_len) * char_width;
    return LOG_FN_OUT_DEBUG(ret);
}
__declspec(naked) static void override_chunk_and_render_text_incr_x()
{
    __asm
    {
        // Save registers
        push eax
        push ecx
        push edx

        // Update the x position stored in ebx
        push dword ptr [esp + 0x24]
        push ebx
        lea eax, dword ptr [esp + 0x5C]
        push eax
        call override_chunk_and_render_text_incr_x_cdecl
        add esp, 0xC
        mov ebx, eax

        // Restore registers
        pop edx
        pop ecx
        pop eax

        // Continue mid-hooked function
        jmp continue_chunk_and_render_text_incr_x
    }
}

static auto original_render_text = (int(*)(int, int, int, int, int, int, int, const char*, int, int))0x00415b20;
static int override_render_text(int a1, int a2, int x, int y, int a5, int a6, int a7, const char* text, int a9, int a10)
{
    LOG_FN_IN_INFO(
        a1,
        a2,
        x,
        y,
        a5,
        a6,
        a7,
        string_or_atom_t::from_string(text),
        a9,
        a10);
    LOG_DEBUG("x=%d y=%d", x, y);
    LOG_BYTES_DEBUG(text, strlen(text));
    if (_ReturnAddress() == (void*)0x0041391E)
    {
        int char_width = config_t::get_instance().choice_font_size.w;
        int text_width = get_text_width(text, strlen(text)) * char_width;
        int new_x = 364 - (text_width / 2);
        LOG_INFO("Adjusting choice text centred position %d -> %d", x, new_x);
        x = new_x;
    }
    int ret = original_render_text(a1, a2, x, y, a5, a6, a7, text, a9, a10);
    return LOG_FN_OUT_INFO(ret);
}

static auto continue_render_text_incr_x = (void*)0x00415dd2;
static int override_render_text_incr_x_cdecl(uint32_t ch, uint32_t x_base, uint32_t y_base, int char_width, int index)
{
    LOG_FN_IN_DEBUG(
        x_base,
        y_base,
        ch,
        char_width,
        index);
    static uint32_t prev_char = 0;
    static int cur_index = 0;
    if (index == 0)
    {
        cur_index = 0;
    }
    else
    {
        cur_index += get_utf8_char_draw_width(prev_char);
    }
    LOG_DEBUG("prev_char=%08X cur_index=%d", prev_char, cur_index);
    prev_char = ch;
    int ret = cur_index * char_width;
    return LOG_FN_OUT_DEBUG(ret);
}
__declspec(naked) static void override_render_text_incr_x()
{
    __asm
    {
        // Save registers
        push eax
        push ecx
        push edx

        // Update the x position stored in edi
        mov eax, dword ptr [esp + 0x20]
        mov ecx, dword ptr [esp + 0xe4]
        mov edx, dword ptr [esp + 0xe0]
        push eax
        push ecx
        push edx
        mov eax, dword ptr [esp + 0xe8]
        push eax
        push esi
        call override_render_text_incr_x_cdecl
        add esp, 0x14
        mov edi, eax

        // Restore registers
        pop edx
        pop ecx
        pop eax

        // Continue mid-hooked function
        jmp continue_render_text_incr_x
    }
}

// This function progressively renders text over time to give the
// text speed effect. It iterates over characters in SJIS encoding so
// we change it to iterate with UTF-8 instead.
// This is a modified snippet from Ghidra.
static auto original_paced_render_text = (int(*)(int))0x004145d0;
static int override_paced_render_text_cdecl(int param_1, int unaff_EDI)
{
    LOG_FN_IN_INFO(
        param_1,
        unaff_EDI);

    int *DAT_004fad54 = (int *)0x004fad54;
    int *DAT_004fa5a0 = (int *)0x004fa5a0;
    int *DAT_009138d0 = (int *)0x009138d0;
    int *DAT_009138d8 = (int *)0x009138d8;
    int *DAT_009138d4 = (int *)0x009138d4;
    int *_DAT_009138cc = (int *)0x009138cc;
    int *_DAT_009138dc = (int *)0x009138dc;
    int *_DAT_009138e0 = (int *)0x009138e0;
    int *_DAT_009138e4 = (int *)0x009138e4;

    // char cVar1;
    // int iVar2;
    int iVar3;
    // int unaff_EDI;

    iVar3 = 0;
    if (param_1 != 0) {
        while (*(char *)(iVar3 + unaff_EDI) != '\0') {
            if (((DAT_004fad54)[*DAT_004fa5a0 + iVar3 / 4] != 0) &&
                ((DAT_004fad54)[*DAT_004fa5a0 + iVar3 / 4] != 999)) {
                if (*DAT_009138d0 != 0) {
                    //   FUN_00458a70();
                    __asm
                    {
                        mov     ecx, param_1 
                        mov     eax, 0x009138cc
                        mov     edx, 0x00458a70
                        call    edx
                    }
                    LOG_FN_OUT_INFO(iVar3);
                    return iVar3;
                }
                if ((*DAT_009138d4 < *DAT_009138d8) || (*DAT_009138d8 == 0)) {
                    *DAT_009138d8 = (DAT_004fad54)[*DAT_004fa5a0 + iVar3 / 4];
                    if (*DAT_009138d8 == 0) {
                        *_DAT_009138cc = 0;
                        *DAT_009138d4 = 0;
                        *_DAT_009138dc = 1;
                        *_DAT_009138e0 = 0;
                        *_DAT_009138e4 = 0;
                        LOG_FN_OUT_INFO(iVar3);
                        return iVar3;
                    }
                    *_DAT_009138cc = 0;
                    *DAT_009138d0 = 1;
                    *DAT_009138d4 = 0;
                    *_DAT_009138dc = 1;
                    *_DAT_009138e0 = 0;
                    *_DAT_009138e4 = 0;
                    LOG_FN_OUT_INFO(iVar3);
                    return iVar3;
                }
                (DAT_004fad54)[*DAT_004fa5a0 + iVar3 / 4] = 0;
            }
            *DAT_009138d8 = 0;
            *DAT_009138d4 = 0;
            *DAT_009138d0 = 0;

            // Replaced with UTF-8 version
            // cVar1 = *(char *)(iVar3 + 1 + unaff_EDI);
            // if (cVar1 == '\0') {
            //     iVar3 = iVar3 + 1;
            // }
            // else {
            //     iVar2 = __ismbclegal((uint)CONCAT11(*(undefined1 *)(iVar3 + unaff_EDI),cVar1));
            //     if (iVar2 == 0) {
            //         if (*(char *)(iVar3 + unaff_EDI) != '\\') {
            //             iVar3 = iVar3 + 1;
            //         }
            //         else {
            //             iVar3 = iVar3 + 2;
            //         }
            //     }
            //     else {
            //         iVar3 = iVar3 + 2;
            //     }
            // }
            const char* c = (const char*)(iVar3 + unaff_EDI);
            int utf8_len = encoding_get_utf8_char_len(c);
            if (*c == '\\') iVar3++;
            iVar3 += utf8_len;

            param_1 = param_1 + -1;
            if (param_1 == 0) {
                LOG_FN_OUT_INFO(iVar3);
                return iVar3;
            }
        }
    }
    LOG_FN_OUT_INFO(iVar3);
    return iVar3;
}
__declspec(naked) static int override_paced_render_text(int param_1)
{
    __asm
    {
        push edi
        push [esp + 0x8] // param_1
        call override_paced_render_text_cdecl
        add esp, 0x8
        ret
    }
}

// This function counts the number of characters to be rendered in a row
// and returns additional statistics. This overriden implementation fixes
// the text width calculation for UTF8. This is commented out as I have not
// seen any actual impact of applying this patch.
//
// static auto original_count_row_chars = (void*)0x0043cd70;
// static int override_count_row_chars_cdecl(
//     const char *text,
//     int target_line,
//     int *out_total_width,
//     uint32_t *out_last_attr,
//     const uint32_t *glyph_data_array)
// {
//     LOG_FN_IN_DEBUG(
//         string_or_atom_t::from_string(text),
//         target_line,
//         out_total_width,
//         out_last_attr,
//         glyph_data_array);
//     int count = 0;
//     int len = strlen(text);
//     double scale_a = *(double*)0x004d6ab8;
//     double scale_b = *(double*)0x004d6b68;
//     std::optional<double> char_width;
//     for (int i = 0; i < len; i++)
//     {
//         uint32_t entry = glyph_data_array[i];
//         int line = (entry >> 20) & 0x7;
//         if (line == target_line)
//         {
//             uint32_t raw_width = entry >> 23;
//             if (raw_width != 0)
//             {
//                 *out_last_attr = (entry >> 2) & 0x1FF;
//             }
//             char_width = ((double)raw_width * scale_a) * scale_b;
//             count++;
//         }
//         else if (line > target_line)
//         {
//             break;
//         }
//     }
//
//     if (char_width.has_value())
//     {
//         *out_total_width = get_text_width(text, count) * (int)char_width.value();
//     }
//     else
//     {
//         *out_total_width = 0;
//     }
//     return LOG_FN_OUT_DEBUG(count, *out_total_width);
// }
// __declspec(naked) static void override_count_row_chars()
// {
//     __asm
//     {
//         push [esp + 0x10]
//         push [esp + 0x10]
//         push [esp + 0x10]
//         push [esp + 0x10]
//         push eax
//         call override_count_row_chars_cdecl
//         add esp, 0x14
//         ret
//     }
// }

// The Glyph cache is an array of glyph and metric data entries, indexed by
// the character's little endian integer value. Each entry is 0x18 bytes.
// SJIS goes up to 0xFFFF (1.5 MB) but UTF-8 goes up to 0xBFBF8FF4 which would
// be a massive array in memory (77 GB). Instead, we change the indexing logic
// to use the unicode codepoint instead which only goes up to 0x10FFFF (27 MB).
static const char log_glyph_cache_read_entry[] = "override_glyph_cache_read_entry(chr=0x%08X)";
static auto original_glyph_cache_read_entry = (int(__stdcall *)(int, int, int, int, int))0x0045a6d0;
__declspec(naked) static int override_glyph_cache_read_entry(int a1, int a2, int a3, uint32_t chr, int a5)
{
    __asm
    {
        // Save EAX
        push eax

        // Log
        push [esp + 0x14] // push chr
        lea eax, log_glyph_cache_read_entry
        push eax
        push 1 // log_level_t::debug
        call log_basic
        add esp, 0xC

        // Convert chr to codepoint
        push [esp + 0x14] // push chr
        call encoding_get_utf8_codepoint
        add esp, 0x4
        mov [esp + 0x14], eax // mov chr, eax

        // Restore EAX and call original function
        pop eax
        jmp original_glyph_cache_read_entry
    }
}

static const char log_glyph_cache_read_flag[] = "override_glyph_cache_read_flag(chr=0x%08X)";
static auto original_glyph_cache_read_flag = (int(__stdcall *)(int, int, int))0x0045a640;
__declspec(naked) static int override_glyph_cache_read_flag(int a1, int a2, uint32_t chr)
{
    __asm
    {
        // Log
        push [esp + 0xC] // push chr
        lea eax, log_glyph_cache_read_flag
        push eax
        push 1 // log_level_t::debug
        call log_basic
        add esp, 0xC

        // Convert chr to codepoint
        push [esp + 0xC] // push chr
        call encoding_get_utf8_codepoint
        add esp, 0x4
        mov [esp + 0xC], eax // mov chr, eax

        // Call original function
        jmp original_glyph_cache_read_flag
    }
}

static const char log_glyph_cache_write_entry[] = "override_glyph_cache_write_entry(chr=0x%08X)";
static auto original_glyph_cache_write_entry = (int(__stdcall *)(int, int, int, int))0x0045a450;
__declspec(naked) static int override_glyph_cache_write_entry(int a1, int a2, int a3, int a4)
{
    __asm
    {
        // Save EAX and ECX
        push ecx
        push eax

        // Log
        push eax
        lea eax, log_glyph_cache_write_entry
        push eax
        push 1 // log_level_t::debug
        call log_basic
        add esp, 0xC

        // Restore EAX and convert to codepoint.
        // EAX is already on the stack so no need to pop and push again.
        call encoding_get_utf8_codepoint
        add esp, 0x4

        // Restore ECX and call original function
        pop ecx
        jmp original_glyph_cache_write_entry
    }
}

// The backlog text buffer is an array of fixed-max-length lines of text.
// The max length is 0x35 bytes which guarantees space for 26 SJIS characters.
// In UTF-8, characters can be much bigger - up to 4 bytes so you are only
// guaranteed space for 13 characters. This is too small.
//
// The 0x35 byte limit is scattered hardcoded in many places, including as the
// size of a few stack buffers. Patching this requires patching references to
// the number 0x35 and redirecting references to those stack buffers to larger
// static buffers. This patch increases the max length to 0x7F bytes which
// allows for 31 characters.
//
// There is a second buffer alongside the backlog text buffer which
// stores character metadata. This buffer is double the size of the text buffer.
// Patching this buffer is trickier because many instructions use 0x6A(=2*0x35)
// as a signed 1-byte immediate argument. Increasing the byte beyond 0x7F will
// flip the integer negative and there is not much code space to use a larger
// immediate value. This buffer only needs to be **at least** big enough so we
// over-allocate to a clean power of two: 0x100, allowing us to use compact
// bitshifts for multiplication etc.
static char backlog_line_buffer_scratch[10000];
static const char log_backlog_init_strcpy_func[] = "override_backlog_init_strcpy esi=%08X";
static auto original_backlog_init_strcpy = (int(*)(int, char*, int, int, int))0x004342c0;
__declspec(naked) static int override_backlog_init_strcpy(int a1, char* str, int a3, int a4, int a5)
{
    __asm
    {
        push eax
        push ecx
        push edx

        push esi
        lea eax, log_backlog_init_strcpy_func
        push eax
        push 1 // log_level_t::debug
        call log_basic
        add esp, 0xC

        // modify str to point to backlog_line_buffer_scratch
        lea eax, [backlog_line_buffer_scratch]
        mov dword ptr [esp + 0x14], eax

        pop edx
        pop ecx
        pop eax
        jmp original_backlog_init_strcpy
    }
}
static void* continue_backlog_buffer_init_line_buf_ref = (void*)0x00434188;
__declspec(naked) static void override_backlog_buffer_init_line_buf_ref()
{
    __asm
    {
        lea ecx, backlog_line_buffer_scratch
        add edx, eax
        jmp continue_backlog_buffer_init_line_buf_ref
    }
}
static void patch_backlog_line_buffer_size()
{
    constexpr uint32_t backlog_line_buffer_new_size = 0x7F;
    byte_patch_t line_len_patches[] = {
        // FUN_004342c0
        { 0x0043434e, 0x34, backlog_line_buffer_new_size - 1 },
        { 0x00434367, 0x34, backlog_line_buffer_new_size - 1 },
        // FUN_00433030
        { 0x004335fb, 0x35, backlog_line_buffer_new_size },
        { 0x0043370b, 0x6b, 0xc1 }, // imul eax, eax, 0x6a -> shl eax, 0x08
        { 0x0043370c, 0xc0, 0xe0 }, //
        { 0x0043370d, 0x6a, 0x08 }, //
        // FUN_00433a80
        { 0x00433af3, 0x35, backlog_line_buffer_new_size },
        { 0x00433b06, 0x6b, 0xc1 }, // imul eax, eax, 0x6a -> shl eax, 0x08
        { 0x00433b07, 0xc0, 0xe0 }, //
        { 0x00433b08, 0x6a, 0x08 }, //
        { 0x00433c86, 0x35, backlog_line_buffer_new_size },
        // FUN_00433cc0
        { 0x00433dc2, 0x35, backlog_line_buffer_new_size },
        { 0x00433dce, 0x6b, 0xc1 }, // imul ebx, ebx, 0x6a -> shl ebx, 0x08
        { 0x00433dcf, 0xdb, 0xe3 }, //
        { 0x00433dd0, 0x6a, 0x08 }, //
        { 0x00433ec1, 0x35, backlog_line_buffer_new_size },
        { 0x00433ee4, 0x35, backlog_line_buffer_new_size },
        { 0x00433f4d, 0x35, backlog_line_buffer_new_size },
        { 0x00433fa8, 0x35, backlog_line_buffer_new_size },
        { 0x00433fff, 0x35, backlog_line_buffer_new_size },
        { 0x0043408a, 0x35, backlog_line_buffer_new_size },
        { 0x00434155, 0x6b, 0xc1 }, // imul eax, eax, 0x6a -> shl eax, 0x08
        { 0x00434156, 0xc0, 0xe0 }, //
        { 0x00434157, 0x6a, 0x08 }, //
        { 0x0043415f, 0x35, backlog_line_buffer_new_size },
        { 0x004341ed, 0x35, backlog_line_buffer_new_size },
        { 0x004341f0, 0xf0, 0xf1 }, // add dword ptr [ebp - 0x10], 0x6a -> add dword ptr [ebp - 0x0F], 0x01
        { 0x004341f1, 0x6a, 0x01 },
        { 0x00434246, 0x35, backlog_line_buffer_new_size },
        { 0x00434291, 0x35, backlog_line_buffer_new_size },
        { 0x004340f0, 0x35, backlog_line_buffer_new_size },
        // FUN_00421520
        { 0x0042159c, 0x34, backlog_line_buffer_new_size - 1 },
        { 0x004215b5, 0x34, backlog_line_buffer_new_size - 1 },
        // FUN_00438570
        { 0x004389db, 0x34, backlog_line_buffer_new_size - 1 },
        { 0x004389f9, 0x34, backlog_line_buffer_new_size - 1 },
        // FUN_004320d0
        { 0x0043225e, 0x34, backlog_line_buffer_new_size - 1 },
        { 0x0043227a, 0x34, backlog_line_buffer_new_size - 1 },
    };
    patch_t::patch_bytes(line_len_patches);
}

struct anatano_patch_t : public patch_t
{
    void apply() override
    {
        patch_t::apply();

        HOOK(ismbclegal);
        HOOK(mbcs_safe_trunc);

        HOOK(render_text);
        HOOK(render_text_parent);
        HOOK(chunk_and_render_text);
        HOOK(split_lines_and_render_text);
        HOOK(paced_render_text);
        //HOOK(count_row_chars);

        HOOK(glyph_cache_read_entry);
        HOOK(glyph_cache_read_flag);
        HOOK(glyph_cache_write_entry);

        HOOK(backlog_init_strcpy);
        HOOK_MID(backlog_buffer_init_line_buf_ref, 8);
        patch_backlog_line_buffer_size();
    
        // Since x position is now incrementally tracked (as opposed to
        // being calculated asbolutely by byte_index * font_width + base_x),
        // whitespace characters need to be counted too so don't
        // skip them during rendering. Patch the cmp instructions
        // to compare against \0 which always compares not equal.
        HOOK_MID(chunk_and_render_text_incr_x, 5);
        HOOK_MID(render_text_incr_x, 12);
        byte_patch_t dont_skip_whitespace_patch[] = {
            // 0x20 is space
            { 0x00415c6d, 0x20, 0x00 },
            // 0x8140 is ideographic space
            { 0x00415c76, 0x40, 0x00 },
            { 0x00415c77, 0x81, 0x00 },
        };
        patch_t::patch_bytes(dont_skip_whitespace_patch);

        // The engine's line wrapping logic is based on the byte length of
        // the string multiplied by the font width, compared with the max
        // line width of 0x270 pixels. The byte length logic doesn't work
        // for UTF-8 - you're more likely to see lines wrap early when using
        // larger UTF-8 characters. This patch sets the max line width to
        // 0x7FFF pixels (effectively unlimited). The script file is required
        // to have explicit line breaks otherwise you will see graphical
        // glitches when the screen buffer wraps rows.
        byte_patch_t increase_line_wrap_width_patch[] = {
            { 0x0043caa6, 0x70, 0xFF },
            { 0x0043caa7, 0x02, 0x7F },
            { 0x0043cafd, 0x70, 0xFF },
            { 0x0043cafe, 0x02, 0x7F },
            { 0x0043ccf6, 0x70, 0xFF },
            { 0x0043ccf7, 0x02, 0x7F },
        };
        patch_t::patch_bytes(increase_line_wrap_width_patch);

        // The backlog normally uses "】%s【" to format the name text.
        // I don't know why the brackets are reversed and I don't know why
        // it doesn't render correctly with either SJIS or UTF-8 with this patch,
        // but "[%s]" works.
        const char** backlog_bracket_fmt = (const char**)0x004340E2;
        *backlog_bracket_fmt = "[%s]";
    }

    void* get_app_name_addr() const override
    {
        return (void*)0x004e5b38;
    }

    void* get_config_menu_sample_text_addr() const override
    {
        return (void*)0x004c7650;
    }

    void* get_config_menu_sample_text_name_addr() const override
    {
        return (void*)0x004c7664;
    }

    const char* get_registry_key_name() const override
    {
        return "SOFTWARE\\WillPlus\\anatano";
    }

    const char* get_disp_registry_key_name() const override
    {
        return "SOFTWARE\\WillPlus\\anatano_Disp";
    }
};

static anatano_patch_t anatano_patch;
static auto dummy = []
{
    patch_t::register_patch("anatano", &anatano_patch);
    return 0;
}();
