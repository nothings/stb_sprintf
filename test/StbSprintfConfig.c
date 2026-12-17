// Standalone C checks for targets without a C++ runtime.
// cc -O3 -std=c99 -fsanitize=alignment -fno-sanitize-recover=alignment StbSprintfConfig.c
#ifndef STB_SPRINTF_MIN
#define STB_SPRINTF_MIN 7
#endif
#include "../stb_sprintf.h"
#define STB_SPRINTF_IMPLEMENTATION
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

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    return check_string_copies();
}
