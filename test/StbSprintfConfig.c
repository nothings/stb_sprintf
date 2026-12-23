// Standalone C checks for targets without a C++ runtime.
// cc -O3 -std=c99 -fsanitize=alignment -fno-sanitize-recover=alignment StbSprintfConfig.c
// gcc -Wall -Wextra -pedantic-errors -Werror=format StbSprintfConfig.c
// gcc -O2 -Werror -Wstack-usage=384 -DSTB_SPRINTF_NOFLOAT -DSTB_SPRINTF_NOWIDE -DSTB_SPRINTF_MIN=4 StbSprintfConfig.c
#define STB_SPRINTF_NO_FORMAT_CHECK
#ifndef STB_SPRINTF_MIN
#define STB_SPRINTF_MIN 7
#endif
#include "../stb_sprintf.h"
#define STB_SPRINTF_IMPLEMENTATION
#define STB_SPRINTF_STDIO_IMPLEMENTATION
#include "../stb_sprintf.h"

#include <stdio.h>
#include <string.h>

static int check_string_copies(void)
{
    char Format[12];
    char First[12];
    char Second[12];
    char Text[24];
    // Select each address independently, including the two strings in issue #40.
    for (unsigned Case = 0; Case < 256; ++Case)
    {
        char *Spec = Format + (Case & 3);
        char *Left = First + ((Case >> 2) & 3);
        char *Right = Second + ((Case >> 4) & 3);
        char *Out = Text + 1 + ((Case >> 6) & 3);
        memcpy(Spec, "%s/%s", 6);
        memcpy(Left, "hello", 6);
        memcpy(Right, "world", 6);
        memset(Text, '~', sizeof(Text));
        if (stbsp_sprintf(Out, Spec, Left, Right) != 11 || memcmp(Out, "hello/world", 12) != 0 ||
            Out[-1] != '~' || Out[12] != '~')
        {
            fprintf(stderr, "sprintf alignment case %u failed\n", Case);
            return 1;
        }
        memset(Text, '~', sizeof(Text));
        if (stbsp_snprintf(Out, 10, Spec, Left, Right) != 11 || memcmp(Out, "hello/wor", 10) != 0 ||
            Out[-1] != '~' || Out[10] != '~')
        {
            fprintf(stderr, "snprintf alignment case %u failed\n", Case);
            return 1;
        }
    }
    puts("#40: 256 alignments, full and truncated output OK");
    return 0;
}

// Keep a nonempty macro argument even when MSVC expands a qualifier to nothing.
#define STB_TEST_STRING_LITERAL(x) #x
#define STB_TEST_STRING(x) STB_TEST_STRING_LITERAL((x))

static int check_restricted_buffers(void)
{
    char Storage[64] = "%s:%s";
    char *Out = Storage + 16;
#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
    const char *Qualifier = "(restrict)";
#else
    const char *Qualifier = "()";
#endif
    if (strcmp(STB_TEST_STRING(STBSP__RESTRICT), Qualifier) != 0)
    {
        fputs("Incorrect format qualifier for this language mode\n", stderr);
        return 1;
    }
    // The read-only strings may alias each other. Only the output needs separate storage.
    if (stbsp_snprintf(Out, 48, Storage, Storage, Storage) != 11 || strcmp(Out, "%s:%s:%s:%s") != 0)
    {
        fputs("Formatting into a disjoint slice failed\n", stderr);
        return 1;
    }
    puts("#22: language qualifier and disjoint output OK");
    return 0;
}

static int check_grouped_formats(void)
{
    char Text[32];
    if (sizeof(STB_TEST_STRING(STBSP__ATTRIBUTE_FORMAT(2, 3))) != sizeof("()"))
    {
        fputs("STB_SPRINTF_NO_FORMAT_CHECK must omit the printf attribute\n", stderr);
        return 1;
    }
    if (stbsp_snprintf(Text, sizeof(Text), "%'d", 1234567) != 9 || strcmp(Text, "1,234,567") != 0)
    {
        fputs("Grouped integer failed\n", stderr);
        return 1;
    }
#ifndef STB_SPRINTF_NOFLOAT
    if (stbsp_sprintf(Text, "%'.2f", 1234.5) != 8 || strcmp(Text, "1,234.50") != 0)
    {
        fputs("Grouped float failed\n", stderr);
        return 1;
    }
#endif
    puts("#8: grouped format literals OK");
    return 0;
}

static int check_number_buffer(void)
{
    static const char Expected[] = "0b11111111,11111111,11111111,11111111,11111111,11111111,11111111,11111111";
    char Text[sizeof(Expected) + 1];
    Text[sizeof(Expected)] = '~';
    if (stbsp_snprintf(Text, sizeof(Expected), "%#'llb", ~0ULL) != (int)sizeof(Expected) - 1 ||
        memcmp(Text, Expected, sizeof(Expected)) != 0 || Text[sizeof(Expected)] != '~')
    {
        fputs("Maximum grouped binary conversion failed\n", stderr);
        return 1;
    }
    if (stbsp_sprintf(Text, "%w8d %w16u %w32x %w64d", 0x1ff, 0x1ffff, ~0u, -5LL) != 20 ||
        strcmp(Text, "-1 65535 ffffffff -5") != 0)
    {
        fputs("Integer bit width lengths failed\n", stderr);
        return 1;
    }
#ifdef STB_SPRINTF_NOFLOAT
    if (stbsp_sprintf(Text, "%f:%d", 1.25, 42) != 11 || strcmp(Text, "No float:42") != 0)
    {
        fputs("Integer-only argument handling failed\n", stderr);
        return 1;
    }
#endif
    puts("#9: numeric scratch boundary OK");
    return 0;
}

static stb_sprintf_stringslice make_slice(char const *Text, size_t Count)
{
    stb_sprintf_stringslice Slice;
    Slice.ptr = Text;
    Slice.count = Count;
    return Slice;
}

static int check_slices(void)
{
    static const char Expected[] = "(7) voila: slice|   xy:42";
    char Text[sizeof(Expected)];
    if (stbsp_snprintf(Text, sizeof(Text), "(%d) voila: %v|%5.2v:%d", 7, make_slice("slice of text", 5),
                       make_slice("xyz", 3), 42) != (int)sizeof(Expected) - 1 ||
        memcmp(Text, Expected, sizeof(Expected)) != 0)
    {
        fputs("String slice arguments failed\n", stderr);
        return 1;
    }
    puts("string slices: struct arguments by value OK");
    return 0;
}

static int check_wide_text(void)
{
#ifdef STB_SPRINTF_NOWIDE
    // The wide forms read a char string or a char, and the arguments after them stay in step.
    char Narrow[32];
    if (stbsp_sprintf(Narrow, "%w32c%w16s|%ls|%lc|%lv:%d", 'x', "y", "narrow", 'z', make_slice("slice", 2), 42) != 17 ||
        strcmp(Narrow, "xy|narrow|z|sl:42") != 0)
    {
        fputs("Wide forms without wide text failed\n", stderr);
        return 1;
    }
    puts("wide text: omitted, wide forms read as %s and %c OK");
    return 0;
#else
    // wchar_t holds UTF-16 on Windows and UTF-32 elsewhere. Both must give the same UTF-8.
    static const char Expected[] = "a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80|\xe2\x82\xac|  \xe2\x82\xac|\xf0\x9f\x98\x80";
    char Text[sizeof(Expected) + 1];
    Text[sizeof(Expected)] = '~';
    if (stbsp_snprintf(Text, sizeof(Expected), "%ls|%lc|%5.4ls|%.6ls", L"a\u00e9\u20ac\U0001F600", L'\u20ac',
                       L"\u20ac\u20ac", L"\U0001F600\u20ac") != (int)sizeof(Expected) - 1 ||
        memcmp(Text, Expected, sizeof(Expected)) != 0 || Text[sizeof(Expected)] != '~')
    {
        fputs("Wide text conversion failed\n", stderr);
        return 1;
    }
    {
        // A wide slice counts elements: one for the last character in UTF-32 and two in UTF-16.
        static const wchar_t Wide[] = L"a\u20ac\U0001F600";
        stb_sprintf_wideslice Slice;
        Slice.ptr = Wide;
        Slice.count = sizeof(Wide) / sizeof(Wide[0]) - 1;
        if (stbsp_snprintf(Text, sizeof(Expected), "%lv|%.4lv:%d", Slice, Slice, 42) != 16 ||
            memcmp(Text, "a\xe2\x82\xac\xf0\x9f\x98\x80|a\xe2\x82\xac:42", 17) != 0)
        {
            fputs("Wide slice conversion failed\n", stderr);
            return 1;
        }
    }
    printf("wide text: %u-bit wchar_t OK\n", (unsigned)sizeof(wchar_t) * 8);
    return 0;
#endif
}

static int check_stdout(void)
{
    int const written = stbsp_printf("printf: %s %c%c\n", "chunked output", 'O', 'K');
    if (written != (int)sizeof("printf: chunked output OK\n") - 1 || stbsp_printf("%s", "") != 0)
    {
        fputs("Incorrect printf return count\n", stderr);
        return 1;
    }
    return 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    return check_string_copies() || check_restricted_buffers() || check_grouped_formats() || check_number_buffer() || check_slices() || check_wide_text() ||
           check_stdout();
}
