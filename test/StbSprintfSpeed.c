// cc -O2 -std=c99 StbSprintfSpeed.c -lm -o speed  |  cl /O2 StbSprintfSpeed.c
// --check only formats samples. Timings use the best batch over a per-row budget.
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif
#define STB_SPRINTF_IMPLEMENTATION
#include "../stb_sprintf.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#ifdef __linux__
#include <sched.h>
#include <sys/resource.h>
#endif
#endif

#define DIGITS "0123456789012345678901234567890123456789012345678901234567890123"

static const char Literal[] =
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstringstringstringstringstringstringstringstring"
    "stringstringstringstringstring";

static const char SpacedLiteral[] =
    "strin stringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring tringstring tringstring tringstring tring"
    "string tringstring tringstring";

typedef int (*Printer)(char *Out, const char *Format, ...);

typedef enum
{
    CopyLiteral, CopyStrings, PrintSigned, PrintHex, PrintFloat, PrintDouble, PrintWide
} InputKind;

typedef struct
{
    const char *Name;
    const char *Format;
    InputKind Kind;
    uint32_t Count;
    double Real;
    long long Wide;
} Workload;

// Positive binary32: every significand for exponents -21 through 21.
#define FLOAT_COUNT (43u << 23)
static const Workload Workloads[] =
{
    { "literal",     Literal,       CopyLiteral, 0x137ffff,   0,          0 },
    { "with spaces", SpacedLiteral, CopyLiteral, 0x137ffff,   0,          0 },
    { "%d",          "%d",          PrintSigned, 0xfffff,     0,          0 },
    { "%24d",        "%24d",        PrintSigned, 0x3fffffff,  0,          0 },
    { "%x",          "%x",          PrintHex,    0x3fffffff,  0,          0 },
    { "%08x",        "%08x",        PrintHex,    0x3fffffff,  0,          0 },
    { "%f",          "%f",          PrintFloat,  FLOAT_COUNT, 0,          0 },
    { "%e",          "%e",          PrintFloat,  FLOAT_COUNT, 0,          0 },
    { "%g",          "%g",          PrintFloat,  FLOAT_COUNT, 0,          0 },
    { "%f small",    "%f l",        PrintDouble, 0xfffffff,   5.234e-300, 0 },
    { "%f large",    "%f b",        PrintDouble, 0x7ffffff,   1.234e+300, 0 },
    { "%e small",    "%e l",        PrintDouble, 0xfffffff,   5.234e-300, 0 },
    { "%e large",    "%e b",        PrintDouble, 0xfffffff,   1.234e+300, 0 },
    { "%.320f",      "%.320f",      PrintDouble, 0x7ffffff,   5.234e-300, 0 },
    { "%a",          "%a",          PrintDouble, 0x1fffffff,  1.234e+300, 0 },
    { "%lld small",  "%lld",        PrintWide,   0x3fffffff,  0,          24234LL },
    { "%lld large",  "%lld",        PrintWide,   0x1fffffff,  0,          0x34557838567345LL },
    { "%s%s%s",      "%s%s%s",      CopyStrings, 0x3ffffff,   0,          0 },
    { "64 chars+%d", DIGITS "%d",   PrintSigned, 0xfffffff,   0,          0 }
};

static int format_sample(Printer Print, char *Out, const Workload *Work, uint32_t Index)
{
    switch (Work->Kind)
    {
        case CopyLiteral:
            return Print(Out, Work->Format);
        case CopyStrings:
            return Print(Out, Work->Format, DIGITS, DIGITS, DIGITS);
        case PrintSigned:
            return Print(Out, Work->Format, (int)Index);
        case PrintHex:
            return Print(Out, Work->Format, (unsigned)Index);
        case PrintWide:
            return Print(Out, Work->Format, Work->Wide);
        case PrintDouble:
            return Print(Out, Work->Format, Work->Real);
        case PrintFloat:
        {
            const uint32_t Bits = ((127u - 21u) << 23) + Index;
            float Value;
            memcpy(&Value, &Bits, sizeof(Value));
            return Print(Out, Work->Format, (double)Value);
        }
    }
    return -1;
}

static int is_sample_valid(const Workload *Work, uint32_t Index)
{
    char Reference[4096];
    char Actual[4096];
    const int ExpectedLength = format_sample(sprintf, Reference, Work, Index);
    const int Length = format_sample(stbsp_sprintf, Actual, Work, Index);
    if (Length < 0 || Length >= (int)sizeof(Actual) || Actual[Length] != '\0' ||
        Length != (int)strlen(Actual) || ExpectedLength < 0 || ExpectedLength >= (int)sizeof(Reference))
    {
        return 0;
    }
    if (strcmp(Reference, Actual) == 0)
    {
        return 1;
    }
    // The two printers need not use the same default hex precision or low decimal digits.
    if (Work->Kind == PrintDouble)
    {
        char *EndA;
        char *EndB;
        const double A = strtod(Reference, &EndA);
        const double B = strtod(Actual, &EndB);
        const double Tolerance = strcmp(Work->Format, "%a") == 0 ? fabs(A) / 16777216.0 : 0.0;
        return EndA != Reference && EndB != Actual && strcmp(EndA, EndB) == 0 && fabs(A - B) <= Tolerance;
    }
    return 0;
}

static double read_seconds(void)
{
#ifdef _WIN32
    LARGE_INTEGER Counter;
    LARGE_INTEGER Frequency;
    QueryPerformanceFrequency(&Frequency);
    QueryPerformanceCounter(&Counter);
    return (double)Counter.QuadPart / (double)Frequency.QuadPart;
#else
    struct timespec Now;
    clock_gettime(CLOCK_MONOTONIC, &Now);
    return Now.tv_sec + Now.tv_nsec * 1e-9;
#endif
}

static void prepare_timing(void)
{
#ifdef _WIN32
    DWORD_PTR Available;
    DWORD_PTR System;
    if (GetProcessAffinityMask(GetCurrentProcess(), &Available, &System))
    {
        // Leave CPU 0 and its usual SMT sibling for the system.
        Available &= ~(DWORD_PTR)3;
        if (Available && !SetThreadAffinityMask(GetCurrentThread(), Available & (~Available + 1)))
        {
            fputs("Could not pin the timing thread.\n", stderr);
        }
    }
    if (!SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL))
    {
        fputs("Could not raise timing priority.\n", stderr);
    }
#elif defined(__linux__)
    cpu_set_t Available;
    if (sched_getaffinity(0, sizeof(Available), &Available) == 0)
    {
        for (int Cpu = 2; Cpu < CPU_SETSIZE; ++Cpu)
        {
            if (CPU_ISSET(Cpu, &Available))
            {
                CPU_ZERO(&Available);
                CPU_SET(Cpu, &Available);
                if (sched_setaffinity(0, sizeof(Available), &Available) != 0)
                {
                    perror("sched_setaffinity");
                }
                break;
            }
        }
    }
    if (setpriority(PRIO_PROCESS, 0, -5) != 0)
    {
        perror("setpriority");
    }
#endif
}

static volatile unsigned Checksum;

static double measure(Printer Print, const Workload *Work, double Budget, int bFull)
{
    char Buffer[4096];
    const uint32_t Batch = 4096;
    const uint32_t Step = bFull ? 1 : Work->Count / Batch;
    const double Start = read_seconds();
    double LastReport = Start;
    double Best = 1e30;
    uint32_t First = 0;
    for (;;)
    {
        const uint32_t N = Work->Count - First < Batch ? Work->Count - First : Batch;
        unsigned Sum = 0;
        const double Before = read_seconds();
        for (uint32_t I = 0; I < N; ++I)
        {
            Sum += (unsigned)format_sample(Print, Buffer, Work, First + I * Step);
        }
        const double Now = read_seconds();
        const double Ns = (Now - Before) * 1e9 / N;
        Checksum += Sum + (unsigned char)Buffer[0];
        if (Ns > 0 && Ns < Best)
        {
            Best = Ns;
        }
        if (!bFull && Now - Start >= Budget)
        {
            return Best;
        }
        if (bFull)
        {
            First += N;
            if (First == Work->Count)
            {
                return (Now - Start) * 1e9 / First;
            }
            if (Now - LastReport >= 1.0)
            {
                printf("  %s %s: %u / %u\n", Work->Name, Print == sprintf ? "libc" : "stb", First, Work->Count);
                LastReport = Now;
            }
        }
    }
}

int main(int argc, char **argv)
{
    int bCheckOnly = 0;
    int bFull = 0;
    int Ms = 40;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 2 && strcmp(argv[1], "--check") == 0)
    {
        bCheckOnly = 1;
    }
    else if (argc == 2 && strcmp(argv[1], "--full") == 0)
    {
        bFull = 1;
    }
    else if (argc == 3 && strcmp(argv[1], "--ms") == 0)
    {
        char *End;
        const long Value = strtol(argv[2], &End, 10);
        if (*End || Value < 1 || Value > 1000)
        {
            fputs("--ms must be 1..1000 per printer per row\n", stderr);
            return 2;
        }
        Ms = (int)Value;
    }
    else if (argc != 1)
    {
        puts("Usage: StbSprintfSpeed [--check | --ms 1..1000 | --full (billions of calls)]");
        return argc == 2 && strcmp(argv[1], "--help") == 0 ? 0 : 2;
    }
    if (!bCheckOnly)
    {
        prepare_timing();
        printf("%s, ns/call. %%a uses each library's default precision.\n", bFull ? "Full range mean" : "Best batch");
        puts("Format             libc        stb    libc/stb");
    }
    for (size_t I = 0; I < sizeof(Workloads) / sizeof(Workloads[0]); ++I)
    {
        const Workload *Work = &Workloads[I];
        const uint32_t Samples[] = { 0, Work->Count / 2, Work->Count - 1 };
        for (size_t J = 0; J < sizeof(Samples) / sizeof(Samples[0]); ++J)
        {
            if (!is_sample_valid(Work, Samples[J]))
            {
                fprintf(stderr, "Sample check failed: %s at input %u\n", Work->Name, (unsigned)Samples[J]);
                return 1;
            }
        }
        if (bCheckOnly)
        {
            printf("%s: OK\n", Work->Name);
        }
        else
        {
            const double Libc = measure(sprintf, Work, Ms * 0.001, bFull);
            const double Stb = measure(stbsp_sprintf, Work, Ms * 0.001, bFull);
            printf("%-13s %9.2f  %9.2f  %8.2fx\n", Work->Name, Libc, Stb, Libc / Stb);
        }
    }
    return 0;
}
