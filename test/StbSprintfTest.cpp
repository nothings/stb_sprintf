// c++ -std=c++17 -O2 -pthread StbSprintfTest.cpp -o tests
// cl /std:c++17 /EHsc /O2 StbSprintfTest.cpp
// --full runs long sweeps.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef STB_SPRINTF_MIN
#define STB_SPRINTF_MIN 19 // Exercise partial chunks, including in the middle of a number.
#endif
#include "../stb_sprintf.h"
#define STB_SPRINTF_IMPLEMENTATION
#include "../stb_sprintf.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>
#include "ThirdPartyCases.h"

namespace
{
constexpr int Capacity = 4096;
constexpr char Guard = '~';
static_assert(STB_SPRINTF_MIN >= 1 && STB_SPRINTF_MIN < Capacity);
static_assert(sizeof(float) == 4 && sizeof(double) == 8 && sizeof(int) == 4);

template <class To, class From>
To CopyBits(From Value)
{
    static_assert(sizeof(To) == sizeof(From));
    To Result;
    std::memcpy(&Result, &Value, sizeof(Result));
    return Result;
}

struct Capture
{
    char Chunks[2][STB_SPRINTF_MIN + 1];
    char Bytes[Capacity];
    int Size = 0;
    int Next = 0;
    bool bValid = true;

    Capture()
    {
        for (char (&Chunk)[STB_SPRINTF_MIN + 1] : Chunks)
        {
            Chunk[STB_SPRINTF_MIN] = Guard;
        }
    }

    static char *Collect(const char *Data, void *User, int Length)
    {
        Capture &State = *static_cast<Capture *>(User);
        if (Data != State.Chunks[State.Next] || Length <= 0 || Length > STB_SPRINTF_MIN ||
            Data[STB_SPRINTF_MIN] != Guard || Length > Capacity - State.Size)
        {
            State.bValid = false;
            return nullptr;
        }
        std::memcpy(State.Bytes + State.Size, Data, Length);
        State.Size += Length;
        State.Next ^= 1;
        return State.Chunks[State.Next];
    }

    static char *CollectAndStop(const char *Data, void *User, int Length)
    {
        Collect(Data, User, Length);
        return nullptr;
    }
};

// The digits of a number in decimal, without leading or trailing zeros, and the
// power of ten of the first digit. A number with no digits is zero.
struct Decimal
{
    std::string Digits;
    int Exponent = 0;
};

// The C library prints the exact value of a double when asked for enough places.
Decimal ExactDecimal(double Value)
{
    char Text[1500];
    const int Length = std::snprintf(Text, sizeof(Text), "%.1100f", std::fabs(Value));
    const std::string All(Text, Length);
    const size_t Point = All.find('.');
    const std::string Digits = All.substr(0, Point) + All.substr(Point + 1);
    const size_t First = Digits.find_first_not_of('0');
    Decimal Result;
    if (First != std::string::npos)
    {
        Result.Exponent = static_cast<int>(Point) - 1 - static_cast<int>(First);
        Result.Digits = Digits.substr(First, Digits.find_last_not_of('0') + 1 - First);
    }
    return Result;
}

// Round to 'Keep' significant digits, with an exact half going to the even
// neighbor. Keep can be zero, to round at the place before the first digit.
void RoundDecimal(Decimal &Number, int Keep)
{
    std::string &Digits = Number.Digits;
    const int Size = static_cast<int>(Digits.size());
    if (Keep >= Size)
    {
        return;
    }
    bool bUp = false;
    if (Keep >= 0)
    {
        const bool bHalf = Digits[Keep] == '5' && Keep + 1 == Size;
        const bool bOdd = Keep > 0 && ((Digits[Keep - 1] - '0') & 1);
        bUp = bHalf ? bOdd : Digits[Keep] >= '5';
    }
    Digits.resize(std::max(Keep, 0));
    if (bUp)
    {
        int Index = Keep - 1;
        while (Index >= 0 && Digits[Index] == '9')
        {
            Digits[Index] = '0';
            --Index;
        }
        if (Index >= 0)
        {
            ++Digits[Index];
        }
        else
        {
            Digits.insert(Digits.begin(), '1');
            ++Number.Exponent;
        }
    }
    Digits.erase(Digits.find_last_not_of('0') + 1);
    if (Digits.empty())
    {
        Number.Exponent = 0;
    }
}

// What stb_sprintf documents for %e, %f and %g: the exact value rounded once to at
// most 18 significant digits, then zeros. OutWanted is the number of significant
// digits that the format asks for.
std::string LimitedDecimal(Decimal Number, char Conversion, int Precision, bool bAlternate, bool bNegative, int &OutWanted)
{
    if (Conversion == 'g' && Precision == 0)
    {
        Precision = 1;
    }
    OutWanted = Conversion == 'f' ? Number.Exponent + 1 + Precision : (Conversion == 'e' ? Precision + 1 : Precision);
    RoundDecimal(Number, std::min(OutWanted, 18));
    bool bScientific = Conversion == 'e';
    int Places = Precision;
    if (Conversion == 'g')
    {
        // The notation follows the exponent after rounding.
        bScientific = Number.Exponent < -4 || Number.Exponent >= Precision;
        Places = bScientific ? Precision - 1 : Precision - 1 - Number.Exponent;
    }
    // The power of ten of the first digit printed and of the digit before the point.
    const int Top = bScientific ? Number.Exponent : std::max(Number.Exponent, 0);
    const int Unit = bScientific ? Number.Exponent : 0;
    std::string Text = bNegative ? "-" : "";
    for (int Power = Top; Power >= Unit - Places; --Power)
    {
        const int Index = Number.Exponent - Power;
        if (Power == Unit - 1)
        {
            Text += '.';
        }
        Text += Index >= 0 && Index < static_cast<int>(Number.Digits.size()) ? Number.Digits[Index] : '0';
    }
    if (Places == 0 && bAlternate)
    {
        Text += '.';
    }
    else if (Conversion == 'g' && !bAlternate && Places > 0)
    {
        Text.erase(Text.find_last_not_of('0') + 1);
        if (Text.back() == '.')
        {
            Text.pop_back();
        }
    }
    if (bScientific)
    {
        char Suffix[16];
        std::snprintf(Suffix, sizeof(Suffix), "e%+03d", Number.Exponent);
        Text += Suffix;
    }
    return Text;
}

struct TestCases
{
    int Count = 0;
    int Failed = 0;
    int SelectedIssue = 0;

    bool WantsIssue(int Number) const
    {
        return SelectedIssue == 0 || SelectedIssue == Number;
    }

    void Fail(const char *Format, const char *Reason)
    {
        ++Failed;
        if (Failed <= 20)
        {
            std::printf("  FAIL case %d [%s]: %s\n", Count, Format, Reason);
        }
    }

    void Require(bool bSuccess, const char *Name)
    {
        ++Count;
        if (!bSuccess)
        {
            Fail(Name, "check failed");
        }
    }

    void CheckOutput(const std::string &Expected, const char *Format, va_list Arguments)
    {
        ++Count;
        char Text[Capacity + 1];
        std::memset(Text, Guard, sizeof(Text));
        va_list Args;
        va_copy(Args, Arguments);
        const int Length = stbsp_vsprintf(Text, Format, Args);
        va_end(Args);
        if (Length < 0 || Length >= Capacity || Text[Length] != '\0' || Text[Length + 1] != Guard)
        {
            Fail(Format, "vsprintf length or termination");
            return;
        }
        const std::string Actual(Text, Length);
        if (Actual != Expected)
        {
            Fail(Format, "vsprintf bytes");
            if (Failed <= 20)
            {
                std::printf("    expected %zu '%.*s', got %d '%.*s'\n", Expected.size(),
                            static_cast<int>(Expected.size()), Expected.data(), Length, Length, Text);
            }
            return;
        }

        Capture State;
        va_copy(Args, Arguments);
        const int Streamed = stbsp_vsprintfcb(Capture::Collect, &State, State.Chunks[0], Format, Args);
        va_end(Args);
        if (!State.bValid || Streamed != Length || State.Size != Length || std::memcmp(Text, State.Bytes, Length))
        {
            Fail(Format, "callback chunks, guard, or length");
            return;
        }

        va_copy(Args, Arguments);
        const int Counted = stbsp_vsnprintf(nullptr, 0, Format, Args);
        va_end(Args);
        if (Counted != Length)
        {
            Fail(Format, "vsnprintf length-only result");
            return;
        }
        int const Bounds[] = { 1, std::max(1, Length), Length + 1, std::max(1, STB_SPRINTF_MIN - 1),
                               STB_SPRINTF_MIN, STB_SPRINTF_MIN + 1 };
        for (int Bound : Bounds)
        {
            char Buffer[Capacity + 2];
            std::memset(Buffer, Guard, Bound + 2);
            va_copy(Args, Arguments);
            const int Written = stbsp_vsnprintf(Buffer + 1, Bound, Format, Args);
            va_end(Args);
            const int Kept = std::min(Bound - 1, Length);
            if (Written != Length || std::memcmp(Buffer + 1, Text, Kept) || Buffer[1 + Kept] != '\0' ||
                Buffer[0] != Guard || Buffer[Bound + 1] != Guard)
            {
                Fail(Format, "vsnprintf prefix, guard, length, or termination");
                if (Failed <= 20)
                {
                    std::printf("    capacity %d, expected return %d, got %d\n", Bound, Length, Written);
                }
                return;
            }
        }
    }

    void Expect(const std::string &Expected, const char *Format, ...)
    {
        va_list Args;
        va_start(Args, Format);
        CheckOutput(Expected, Format, Args);
        va_end(Args);
    }

    // Check one %e, %f or %g conversion against the exact value rounded once to at
    // most 18 significant digits. Where the format asks for no more than that, the
    // C library must print the same, and from 17 digits the text must read back
    // as the same double.
    void ExpectDecimal(const Decimal &Exact, char Conversion, int Precision, bool bAlternate, double Value)
    {
        char Format[24];
        std::snprintf(Format, sizeof(Format), "%%%s.%d%c", bAlternate ? "#" : "", Precision, Conversion);
        int Wanted;
        const std::string Expected = LimitedDecimal(Exact, Conversion, Precision, bAlternate, std::signbit(Value), Wanted);
        const int PriorFailures = Failed;
        Expect(Expected, Format, Value);
        if (Wanted <= 18)
        {
            char Reference[Capacity];
            const int Length = std::snprintf(Reference, sizeof(Reference), Format, Value);
            const std::string Library(Reference, std::max(std::min(Length, Capacity - 1), 0));
            bool bLibraryAgrees = Length >= 0 && Library == Expected;
#ifdef __GLIBC__
            // When rounding carries %#g from fixed into scientific notation, glibc
            // leaves out the zeros after the point: "1.e+06" for "1.00000e+06".
            const size_t Point = Expected.find('.');
            const size_t Marker = Expected.find('e');
            if (!bLibraryAgrees && bAlternate && Conversion == 'g' && Marker != std::string::npos &&
                Exact.Exponent < std::max(Precision, 1) &&
                Expected.find_first_not_of('0', Point + 1) == Marker)
            {
                bLibraryAgrees = Library == Expected.substr(0, Point + 1) + Expected.substr(Marker);
            }
#endif
            Require(bLibraryAgrees, Format);
            if (!bLibraryAgrees && Failed <= 20)
            {
                std::printf("    C library printed '%s'\n", Library.c_str());
            }
        }
        if (Wanted >= 17)
        {
            Require(CopyBits<uint64_t>(std::strtod(Expected.c_str(), nullptr)) == CopyBits<uint64_t>(Value), Format);
        }
        if (Failed != PriorFailures && Failed <= 20)
        {
            std::printf("    value %a, expected '%s'\n", Value, Expected.c_str());
        }
    }

    void ExpectFirstChunk(const std::string &Expected, const char *Format, ...)
    {
        Capture State;
        va_list Args;
        va_start(Args, Format);
        const int Written = stbsp_vsprintfcb(Capture::CollectAndStop, &State, State.Chunks[0], Format, Args);
        va_end(Args);
        Require(State.bValid && Written == State.Size && std::string(State.Bytes, State.Size) == Expected, Format);
    }

    void Compare(const char *Format, ...)
    {
        char Reference[Capacity];
        va_list Args;
        va_start(Args, Format);
        const int Length = std::vsnprintf(Reference, sizeof(Reference), Format, Args);
        va_end(Args);
        if (Length < 0 || Length >= Capacity)
        {
            Require(false, "reference formatting");
            return;
        }
        va_start(Args, Format);
        CheckOutput(std::string(Reference, Length), Format, Args);
        va_end(Args);
    }

    void Run(const char *Name, void (*CheckGroup)(TestCases &))
    {
        const int Start = Count;
        const int PriorFailures = Failed;
        CheckGroup(*this);
        std::printf("%-22s %5d checks, %d unexpected\n", Name, Count - Start, Failed - PriorFailures);
    }
};

void TestBuffers(TestCases &Tests)
{
    char Buffer[1024];
    const char *Format = "hello world wtf %s\n";
    int Length = stbsp_snprintf(Buffer, 10, Format, "and stuff");
    Tests.Require(Length == 26 && std::strcmp(Buffer, "hello wor") == 0, "snprintf truncation");
    Tests.Require(stbsp_snprintf(nullptr, 0, Format, "and stuff") == Length, "snprintf count");
    Length = stbsp_sprintf(Buffer, "%d  %600s", 3, "abc");
    Tests.Require(Length == 603 && std::strlen(Buffer) == 603, "sprintf long field");
    Length = stbsp_snprintf(Buffer, 550, "%d  %600s", 3, "abc");
    Tests.Require(Length == 603 && std::strlen(Buffer) == 549, "snprintf long field");
    Length = stbsp_snprintf(Buffer, 600, "%510s     %c", "a", 'b');
    Tests.Require(Length == 516 && Buffer[515] == 'b' && Buffer[516] == '\0', "snprintf chunk boundary");
    Tests.Compare("%s/%s", "hello", "world");
    Tests.Compare("%*.*d/%.3s/%%", 27, 8, -51, "abcdef");
    Tests.Expect(std::string("X\0X", 3), "X%cX", 0);
    Tests.Expect("", "");
    int Position = -1;
    Tests.Expect("aaa ", "%.3s %n", "aaaaaaaaaaaaa", &Position);
    Tests.Require(Position == 4, "%n");
    Position = -1;
    Length = stbsp_snprintf(Buffer, 10, "%600s%n!", "end", &Position);
    Tests.Require(Length == 601 && Position == 600, "count across callback chunks");
    stbsp_set_separators(' ', ',');
    Tests.Expect("12 345,678900", "%'f", 12345.6789);
    stbsp_set_separators(',', '.');
    Tests.Expect("12,345.50", "%'.2f", 12345.5);
}

void TestExtensions(TestCases &Tests)
{
    Tests.Expect("4,000,000,000", "%'u", 4000000000u);
    Tests.Expect("18,400,000,000,000,000,000", "%'llu", 18400000000000000000ULL);

    Tests.Expect("                  1 bytes", "%$$$'20dbytes", 1);
    Tests.Expect("               1.2 Kbytes", "%$$$'20dbytes", 1222);
    Tests.Expect("               3.3 Mbytes", "%$$$'20dbytes", 3444555);
    Tests.Expect("               6.3 Gbytes", "%$$$'20lldbytes", 6777888999LL);
    Tests.Expect("               9.0 Tbytes", "%$$$'20lldbytes", 9888777666555LL);
    Tests.Expect("           1,516.0 Tbytes", "%$$$'20lldbytes", 1666888777666555LL);

    Tests.Expect("                  1 bytes", "%$$$'20.2dbytes", 1);
    Tests.Expect("              1.19 Kbytes", "%$$$'20.2dbytes", 1222);
    Tests.Expect("              3.28 Mbytes", "%$$$'20.2dbytes", 3444555);
    Tests.Expect("              6.31 Gbytes", "%$$$'20.2lldbytes", 6777888999LL);
    Tests.Expect("             -8.99 Tbytes", "%$$$'20.2lldbytes", -9888777666555LL);
    Tests.Expect("          1,516.03 Tbytes", "%$$$'20.2lldbytes", 1666888777666555LL);

    Tests.Expect("000,000,000,000,001 bytes", "%#$$$'020.2dbytes", 1);
    Tests.Expect("000,000,000,001.19 Kbytes", "%#$$$'020.2dbytes", 1222);
    Tests.Expect("000,000,000,003.28 Mbytes", "%#$$$'020.2dbytes", 3444555);
    Tests.Expect("000,000,000,006.31 Gbytes", "%#$$$'020.2lldbytes", 6777888999LL);
    Tests.Expect("-00,000,000,008.99 Tbytes", "%#$$$'020.2lldbytes", -9888777666555LL);
    Tests.Expect("000,000,001,516.03 Tbytes", "%#$$$'020.2lldbytes", 1666888777666555LL);

    Tests.Expect("                   f", "%'20x", 0xfu);
    Tests.Expect("                ffff", "%'20x", 0xffffu);
    Tests.Expect("            fff,ffff", "%'20x", 0xfffffffu);

    Tests.Expect("00000,0000,0000,000f", "%'020x", 0xfu);
    Tests.Expect("00000,0000,0000,ffff", "%'020x", 0xffffu);
    Tests.Expect("00000,0000,0fff,ffff", "%'020x", 0xfffffffu);

    Tests.Expect("                   7", "%'20o", 07u);
    Tests.Expect("                 777", "%'20o", 0777u);
    Tests.Expect("             777,777", "%'20o", 0777777u);

    Tests.Expect("0000,000,000,000,007", "%'020o", 07u);
    Tests.Expect("0000,000,000,000,777", "%'020o", 0777u);
    Tests.Expect("0000,000,000,777,777", "%'020o", 0777777u);

    Tests.Expect("                 101", "%'20b", 5u);
    Tests.Expect("            10100101", "%'20b", 0xa5u);
    Tests.Expect("        101,10100101", "%'20b", 0x5a5u);

    Tests.Expect("00,00000000,00000101", "%'020b", 5u);
    Tests.Expect("00,00000000,10100101", "%'020b", 0xa5u);
    Tests.Expect("00,00000101,10100101", "%'020b", 0x5a5u);

    Tests.Expect("                 0xf", "%#'20x", 0xfu);
    Tests.Expect("              0xffff", "%#'20x", 0xffffu);
    Tests.Expect("          0xfff,ffff", "%#'20x", 0xfffffffu);

    Tests.Expect("0x000,0000,0000,000f", "%#'020x", 0xfu);
    Tests.Expect("0x000,0000,0000,ffff", "%#'020x", 0xffffu);
    Tests.Expect("0x000,0000,0fff,ffff", "%#'020x", 0xfffffffu);

    Tests.Expect("                  07", "%#'20o", 07u);
    Tests.Expect("                0777", "%#'20o", 0777u);
    Tests.Expect("            0777,777", "%#'20o", 0777777u);

    Tests.Expect("0000,000,000,000,007", "%#'020o", 07u);
    Tests.Expect("0000,000,000,000,777", "%#'020o", 0777u);
    Tests.Expect("0000,000,000,777,777", "%#'020o", 0777777u);

    Tests.Expect("               0b101", "%#'20b", 5u);
    Tests.Expect("          0b10100101", "%#'20b", 0xa5u);
    Tests.Expect("      0b101,10100101", "%#'20b", 0x5a5u);

    Tests.Expect("0b00000000,00000101", "%#'019b", 5u);
    Tests.Expect("0b00000000,10100101", "%#'019b", 0xa5u);
    Tests.Expect("0b00000101,10100101", "%#'019b", 0x5a5u);

    Tests.Expect("                   1", "%'20d", 1);
    Tests.Expect("                  11", "%'20d", 11);
    Tests.Expect("                -111", "%'20d", -111);
    Tests.Expect("               1,111", "%'20d", 1111);
    Tests.Expect("          -1,111,111", "%'20d", -1111111);

    Tests.Expect("0000,000,000,000,001", "%'020d", 1);
    Tests.Expect("0000,000,000,000,011", "%'020d", 11);
    Tests.Expect("-000,000,000,000,111", "%'020d", -111);
    Tests.Expect("0000,000,000,001,111", "%'020d", 1111);
    Tests.Expect("-000,000,001,111,111", "%'020d", -1111111);

    Tests.Expect("          1.2346e-01", "%'20.4e", 0.1234567123456);
    Tests.Expect("         -1.2346e+00", "%'20.4e", -1.234567123456);
    Tests.Expect("          1.2346e+01", "%'20.4e", 12.34567123456);
    Tests.Expect("         -1.2346e+02", "%'20.4e", -123.4567123456);
    Tests.Expect("          1.2346e+03", "%'20.4e", 1234.567123456);
    Tests.Expect("         -1.2346e+04", "%'20.4e", -12345.67123456);
    Tests.Expect("          1.2346e+05", "%'20.4e", 123456.7123456);
    Tests.Expect("         -1.2346e+06", "%'20.4e", -1234567.123456);
    Tests.Expect("         -1.0000e+06", "%'20.4e", -1000000.000000);

    Tests.Expect("000,000,001.2346e-01", "%'020.4e", 0.1234567123456);
    Tests.Expect("-00,000,001.2346e+00", "%'020.4e", -1.234567123456);
    Tests.Expect("000,000,001.2346e+01", "%'020.4e", 12.34567123456);
    Tests.Expect("-00,000,001.2346e+02", "%'020.4e", -123.4567123456);
    Tests.Expect("000,000,001.2346e+03", "%'020.4e", 1234.567123456);
    Tests.Expect("-00,000,001.2346e+04", "%'020.4e", -12345.67123456);
    Tests.Expect("000,000,001.2346e+05", "%'020.4e", 123456.7123456);
    Tests.Expect("-00,000,001.2346e+06", "%'020.4e", -1234567.123456);
    Tests.Expect("-00,000,001.0000e+06", "%'020.4e", -1000000.000000);

    Tests.Expect("0x000,001.f9adbedfefbeb000p-4", "%#'029.16a", 0.1234567123456);

    Tests.Expect("              0.1235", "%'20.4f", 0.1234567123456);
    Tests.Expect("             -1.2346", "%'20.4f", -1.234567123456);
    Tests.Expect("             12.3457", "%'20.4f", 12.34567123456);
    Tests.Expect("           -123.4567", "%'20.4f", -123.4567123456);
    Tests.Expect("          1,234.5671", "%'20.4f", 1234.567123456);
    Tests.Expect("        -12,345.6712", "%'20.4f", -12345.67123456);
    Tests.Expect("        123,456.7123", "%'20.4f", 123456.7123456);
    Tests.Expect("     -1,234,567.1235", "%'20.4f", -1234567.123456);
    Tests.Expect("     -1,000,000.0000", "%'20.4f", -1000000.000000);

    Tests.Expect("00,000,000,000.1235", "%'019.4f", 0.1234567123456);
    Tests.Expect("-0,000,000,001.2346", "%'019.4f", -1.234567123456);
    Tests.Expect("00,000,000,012.3457", "%'019.4f", 12.34567123456);
    Tests.Expect("-0,000,000,123.4567", "%'019.4f", -123.4567123456);
    Tests.Expect("00,000,001,234.5671", "%'019.4f", 1234.567123456);
    Tests.Expect("-0,000,012,345.6712", "%'019.4f", -12345.67123456);
    Tests.Expect("00,000,123,456.7123", "%'019.4f", 123456.7123456);
    Tests.Expect("-0,001,234,567.1235", "%'019.4f", -1234567.123456);
    Tests.Expect("-0,001,000,000.0000", "%'019.4f", -1000000.000000);

    Tests.Expect("1.2 kbytes", "%$dbytes", 1222);
    Tests.Expect("3.44 Mbytes", "%$.2dbytes", 3444555);
    Tests.Expect("3.28 Mibytes", "%$$.2dbytes", 3444555);
    Tests.Expect("-8.99TiB", "%_$$.2lldB", -9888777666555LL);
}

void TestStrings(TestCases &Tests)
{
    for (const char *Format : { "%s", "%50s", "%-50s", "%50.3s", "%2.4s", "%-50.3s", "%-2.4s" })
    {
        Tests.Compare(Format, "string");
    }
    std::string LongString;
    for (int Index = 0; Index < 101; ++Index)
    {
        LongString += "string";
    }
    constexpr char Format[] = "longstringlongstringlongstringlongstringlongstring"
                              "longstringlongstringlongstringlongstring%.16s";
    for (int Offset = 0; Offset < 4; ++Offset)
    {
        Tests.Compare("%.16s", LongString.c_str() + Offset);
        Tests.Compare("%s", LongString.c_str() + Offset);
        Tests.Compare(Format + Offset, LongString.c_str() + Offset);
    }
    Tests.Compare("%c", 'a');
    Tests.Compare("%50c", 'b');
    Tests.Compare("%-50c", 'c');
    // Precision on %c is an extension; do not pass it to the reference library.
    Tests.Expect(std::string(49, ' ') + "d", "%50.3c", 'd');
    Tests.Expect(" e", "%2.4c", 'e');
    Tests.Expect("f" + std::string(49, ' '), "%-50.3c", 'f');
    Tests.Expect("g ", "%-2.4c", 'g');
}

void TestPointer(TestCases &Tests, uintptr_t Value)
{
    // libc is free to choose its own pointer spelling. This one follows %#x, with its own text for null.
    char Digits[2 * sizeof(void *) + 3];
    std::snprintf(Digits, sizeof(Digits), "%#llx", static_cast<unsigned long long>(Value));
    std::string const Text = Value ? Digits : "(nullptr)";
    void *Pointer = reinterpret_cast<void *>(Value);
    std::string const Wide(20 - Text.size(), ' ');
    std::string const Narrow(Text.size() < 10 ? 10 - Text.size() : 0, ' ');
    Tests.Expect(Text, "%p", Pointer);
    Tests.Expect(Wide + Text, "%20p", Pointer);
    Tests.Expect(Text + Wide, "%-20p", Pointer);
    Tests.Expect(Wide + Text, "%*p", 20, Pointer);
    Tests.Expect(Narrow + Text, "%10p", Pointer);
    if (Value)
    {
        // The zero flag and a precision add digits after the prefix.
        std::string const Bare = Text.substr(2);
        Tests.Expect("0x" + std::string(18 - Bare.size(), '0') + Bare, "%020p", Pointer);
        Tests.Expect("0x" + std::string(20 - Bare.size(), '0') + Bare, "%.20p", Pointer);
        Tests.Expect(Text + "|" + Text, "%.1p|%1p", Pointer, Pointer);
    }
    else
    {
        // The text for null is padded with spaces, and a precision does not shorten it.
        Tests.Expect("(nullptr)|   (nullptr)|(nullptr)", "%.5p|%12.3p|%.20p", Pointer, Pointer, Pointer);
        Tests.Expect("   (nullptr)|(nullptr)   |(nullptr)   |(nullptr)", "%012p|%-012p|%-12.0p|%0.p", Pointer, Pointer, Pointer,
                     Pointer);
    }
}

void TestIntegers(TestCases &Tests)
{
    constexpr int Values[] = { 0, 1, 12, 123, 1234, 12345, -1, -12, -123, -1234, 0x7fffffff, 0x8000000 };
    for (int Value : Values)
    {
        const unsigned Unsigned = static_cast<unsigned>(Value);
        const long long Wide = Value < 0 ? Value : Value * 0x100000001LL;
        const unsigned long long Bits = static_cast<unsigned long long>(Wide);
        for (const char *Format : { "%d", "%10d", "%10.5d", "%50.20d", "%-10.5d", "%1.4d", "%-1.4d",
                                    "% 010d", "% 10d", "%-010d", "%-10d", "%+010d", "%+10d", "%010d" })
        {
            Tests.Compare(Format, Value);
        }
        Tests.Compare("%*d", 20, Value);
        for (const char *Format : { "%u", "%10u", "%10.5u", "%-10.5u", "%1.4u", "%-1.4u", "%010u",
                                    "%o", "%#o", "%20o", "%20.5o", "%-20.5o", "%5.20o", "%-5.20o", "%020o",
                                    "%x", "%#x", "%10x", "%10.5x", "%-10.5x", "%5.10x", "%-5.10x", "%010x",
                                    "%X", "%#X", "%10X", "%10.5X", "%-10.5X", "%5.10X", "%-5.10X", "%010X" })
        {
            Tests.Compare(Format, Unsigned);
        }
        Tests.Compare("%*u", 20, Unsigned);
        Tests.Compare("%*o", 30, Unsigned);
        Tests.Compare("%*x", 20, Unsigned);
        Tests.Compare("%*X", 20, Unsigned);
        for (const char *Format : { "%lld", "%20lld", "%20.5lld", "% 020lld", "% 20lld", "%-020lld",
                                    "%-20lld", "%+020lld", "%+20lld", "%020lld" })
        {
            Tests.Compare(Format, Wide);
        }
        Tests.Compare("%*lld", 20, Wide);
        for (const char *Format : { "%llu", "%20llu", "%20.5llu", "%020llu",
                                    "%llo", "%#llo", "%40llo", "%40.5llo", "%040llo",
                                    "%llx", "%#llx", "%20llx", "%20.5llx", "%020llx",
                                    "%llX", "%#llX", "%20llX", "%20.5llX", "%020llX" })
        {
            Tests.Compare(Format, Bits);
        }
        Tests.Compare("%*llu", 20, Bits);
        Tests.Compare("%*llo", 40, Bits);
        Tests.Compare("%*llx", 30, Bits);
        for (int Width = 0; Width <= 20; ++Width)
        {
            for (int Precision = 0; Precision <= 20; ++Precision)
            {
                Tests.Compare("%*.*llX", Width, Precision, Bits);
            }
        }
        TestPointer(Tests, static_cast<uintptr_t>(Bits));
    }
}

void TestRounding(TestCases &Tests)
{
    Tests.Expect("0|-0|1", "%.0f|%.0f|%.0f", 0x1.fffffffffffffp-2, -0.5, 0x1.0000000000001p-1);
    Tests.Expect("-2|-4|1.2|1.8", "%.0f|%.0f|%.1f|%.1f", -2.5, -3.5, 1.25, 1.75);
    Tests.Expect("0.0|0.1|0.1", "%.1f|%.1f|%.1f", 0x1.9999999999999p-5, 0.05, 0.149);
    Tests.Expect("2.67|0.3|-0.00", "%.2f|%.1f|%.2f", 2.675, 0.35, -0.0049);

    // One double rounds up to a power of ten at eighteen digits. The converter,
    // called directly, still gives eighteen digits, whichever digit writer it has.
    {
        char Digits[32];
        char const *Start;
        unsigned Length;
        int Position;
        const int bNegative = stbsp__real_to_str(&Start, &Length, Digits, &Position, -1e153, 0);
        Tests.Require(bNegative && Length == 18 && std::string(Start, Length) == "1" + std::string(17, '0') && Position == 154,
                      "stbsp__real_to_str of -1e153");
        Tests.Expect("-1.00000000000000000e+153|1e+153", "%.17e|%.18g", -1e153, 1e153);
    }

    // At 10^19 the multiplier is exact, but the product can lie just above a tie.
    Tests.Expect("0.0000009536743164062|0.0625000000000001527", "%.19f|%.19f", 0x1p-20, 0x1.000000000000bp-4);
    Tests.Expect("1.100000000000000090000", "%.21f", 1.1);
    Tests.Expect("1e+01|2e+01|2e+01", "%.0e|%.0e|%.0e", 14.75, 15.0, 25.0);
    Tests.Expect("1e+03|1.00e+03|0.0001|0.000100", "%.3g|%#.3g|%.3g|%#.3g", 999.5, 999.5, 9.9996e-5, 9.9996e-5);
    Tests.Expect("1,000.00|10,000,000,000,000,000", "%'.2f|%'.0f", 999.999, 1e16);
    Tests.Expect("4.94065645841246544e-324|2e+308", "%.17e|%.1g", 0x1p-1074, std::numeric_limits<double>::max());
    for (int Digits = 1; Digits <= 18; ++Digits)
    {
        for (double Value : { 0x1p-1074, 0x1.ffffffffffffep-1023, 0x1p-1022, 5e-7, 0.1, 0x1p89,
                              std::numeric_limits<double>::max() })
        {
            Tests.Compare("%.*e|%.*g", Digits - 1, Value, Digits, Value);
        }
    }

    // The transition to scientific notation in %g depends on the rounded exponent.
    constexpr double Fraction = 2.0 / 3.0;
    for (double Value : { 2.0 / 30000, 2.0 / 3000, 2.0 / 300, 2.0 / 30, 6 + Fraction, 66 + Fraction,
                          666 + Fraction, 6666 + Fraction, 66666 + Fraction })
    {
        Tests.Compare("%.4g\n", Value);
        Tests.Compare("%.4f\n", Value);
    }
    for (double Value : { 0.1, 0.99, 0.0 })
    {
        Tests.Compare("%.f", Value);
        Tests.Compare("%.g", Value);
        Tests.Compare("%.e", Value);
    }
    for (double Value : { 0.0, 2.0, 0.5 })
    {
        Tests.Compare("%f", Value);
        Tests.Compare("%e", Value);
        Tests.Compare("%g", Value);
    }
    for (const char *Format : { "%f", "%e", "%g" })
    {
        Tests.Expect("nan", Format, CopyBits<double>(0x7ff8000000000000ULL));
        Tests.Expect("-nan", Format, CopyBits<double>(0xfff8000000000000ULL));
        Tests.Expect("inf", Format, CopyBits<double>(0x7ff0000000000000ULL));
        Tests.Expect("-inf", Format, CopyBits<double>(0xfff0000000000000ULL));
    }
    Tests.Expect("0.000000", "%f", 0.0);
    Tests.Expect("-0.000000", "%f", -0.0);
    Tests.Expect("0.000000e+00", "%e", 0.0);
    Tests.Expect("-0.000000e+00", "%e", -0.0);
    Tests.Expect("0", "%g", 0.0);
    Tests.Expect("-0", "%g", -0.0);
    Tests.Compare("%#030.16a", 0.1234567123456);
}

stb_sprintf_stringslice MakeSlice(char const *Text, size_t Count)
{
    stb_sprintf_stringslice Slice = { Text, Count };
    return Slice;
}

// %v takes a pointer and a count as one argument, passed by value.
void TestStringSlices(TestCases &Tests)
{
    constexpr char Text[] = "hello, world";
    Tests.Expect("(7) voila: llo, w!", "(%d) voila: %v!", 7, MakeSlice(Text + 2, 6));
    Tests.Expect("|hello|   hello|hello   |hel|  hel|00hel|", "|%v|%8v|%-8v|%.3v|%5.3v|%05.3v|", MakeSlice(Text, 5),
                 MakeSlice(Text, 5), MakeSlice(Text, 5), MakeSlice(Text, 5), MakeSlice(Text, 5), MakeSlice(Text, 5));
    Tests.Expect("hello|hello", "%.*v|%*.*v", 9, MakeSlice(Text, 5), 2, 8, MakeSlice(Text, 5));

    // Every byte is written, including zeros, and nothing past the count is read.
    char const Open[] = { 'a', '\0', 'b', '\0' };
    Tests.Expect(std::string(Open, 4) + ":7", "%v:%d", MakeSlice(Open, 4), 7);
    Tests.Expect("[]|[]|[a]", "[%v]|[%v]|[%v]", MakeSlice(Text, 0), MakeSlice(nullptr, 0), MakeSlice(Open, 1));

    // Place the struct at each argument position, among integer and floating-point arguments.
    Tests.Expect("ab 1 2 3", "%v %d %d %d", MakeSlice("ab", 2), 1, 2, 3);
    Tests.Expect("1 ab 2 3", "%d %v %d %d", 1, MakeSlice("ab", 2), 2, 3);
    Tests.Expect("1 2 ab 3", "%d %d %v %d", 1, 2, MakeSlice("ab", 2), 3);
    Tests.Expect("1 2 3 ab 4", "%d %d %d %v %d", 1, 2, 3, MakeSlice("ab", 2), 4);
    Tests.Expect("1 ab 2.5 cd 3 ef gh 4", "%d %v %g %v %lld %v %v %d", 1, MakeSlice("ab", 2), 2.5, MakeSlice("cd", 2), 3LL,
                 MakeSlice("ef", 2), MakeSlice("gh", 2), 4);

    // Cross the callback chunks.
    std::string Long;
    for (int Index = 0; Index < 600; ++Index)
    {
        Long += static_cast<char>('a' + Index % 23);
    }
    Tests.Expect("<" + Long + ">", "<%v>", MakeSlice(Long.data(), Long.size()));
}

// The C23 lengths w8, w16, w32 and w64 give the width of an integer in bits.
void TestBitWidths(TestCases &Tests)
{
    Tests.Expect("-1 255 ff 0XFF", "%w8d %w8u %w8x %#w8X", 0x1ff, 0x1ff, 0x1ff, 0x1ff);
    Tests.Expect("-32768 65535 0xffff 177777", "%w16i %w16u %#w16x %w16o", 0x18000, 0x1ffff, 0x1ffff, -1);
    Tests.Expect("-2147483648 4294967295 ffffffff", "%w32d %w32u %w32x", std::numeric_limits<int>::min(), ~0u, ~0u);
    Tests.Expect("-9223372036854775808 18446744073709551615 ffffffffffffffff", "%w64d %w64u %w64x",
                 std::numeric_limits<long long>::min(), ~0ULL, ~0ULL);
    Tests.Expect("  +7|007|1,234,567|11111111|5:6", "%+4w8d|%03w16i|%'w32d|%w8b|%w64d:%d", 7, 7, 1234567, -1, 5LL, 6);
    // Any other width is not a length.
    Tests.Expect("w7d|w128d", "%w7d|%w128d");

    signed char Bytes[] = { -1, 11 };
    short Shorts[] = { -1, 12 };
    int Count = -1;
    long long WideCount = -1;
    Tests.Expect("abcd", "a%w8nb%w16nc%w32nd%w64n", Bytes, Shorts, &Count, &WideCount);
    Tests.Require(Bytes[0] == 1 && Bytes[1] == 11 && Shorts[0] == 2 && Shorts[1] == 12 && Count == 3 && WideCount == 4,
                  "%w8n, %w16n, %w32n and %w64n extents");
}

#ifndef STB_SPRINTF_NOWIDE
// %ls reads wchar_t text. %w16s and %w32s read UTF-16 and UTF-32 on every platform.
void TestWideText(TestCases &Tests)
{
    std::string const Acute = "\xc3\xa9";
    std::string const Euro = "\xe2\x82\xac";
    std::string const Grin = "\xf0\x9f\x98\x80";
    std::string const Replacement = "\xef\xbf\xbd";
    std::string const Mixed = "h" + Acute + "llo " + Euro + " " + Grin;
    Tests.Expect(Mixed + "|" + Mixed + "|" + Mixed, "%ls|%w16s|%w32s", L"h\u00e9llo \u20ac \U0001F600",
                 u"h\u00e9llo \u20ac \U0001F600", U"h\u00e9llo \u20ac \U0001F600");
    Tests.Expect("wide:7:x", "%ls:%d:%c", L"wide", 7, 'x');
    Tests.Expect("     " + Euro + "|" + Euro + "     |00000" + Euro, "%8w16s|%-8w16s|%08w32s",
                 u"\u20ac", u"\u20ac", U"\u20ac");

    // A precision counts bytes and stops before a character that does not fit.
    Tests.Expect("a" + Euro + "|a|a  ||" + Grin, "%.4w16s|%.3w16s|%-3.2w32s|%.0ls|%.7w16s",
                 u"a\u20ac\u20ac", u"a\u20ac\u20ac", U"a\u20ac", L"abc", u"\U0001F600\U0001F600");
    // The array needs no terminator when the precision is reached first.
    char16_t const Open[] = { u'a', u'b', u'c' };
    char32_t const OpenWide[] = { U'a', U'b', U'c' };
    Tests.Expect("abc|abc", "%.3w16s|%.3w32s", Open, OpenWide);

    char16_t const Unpaired[] = { 0xd83d, u'a', 0xde00, 0xd83d, 0xde00, 0xd83d, 0 };
    Tests.Expect(Replacement + "a" + Replacement + Grin + Replacement, "%w16s", Unpaired);
    char32_t const Invalid[] = { 0x110000, 0xd800, U'A', 0x10ffff, 0xffffffffu, 0 };
    Tests.Expect(Replacement + Replacement + "A\xf4\x8f\xbf\xbf" + Replacement, "%w32s", Invalid);

    Tests.Expect("x|" + Acute + "|" + Grin + "|" + Replacement + "|    " + Euro + "|" + Euro + "  ",
                 "%lc|%w16c|%w32c|%w16c|%7w32c|%-5w16c", L'x', u'\u00e9', U'\U0001F600', 0xd83d, U'\u20ac', u'\u20ac');
    Tests.Expect(std::string("a\0b", 3), "a%lcb", 0);
    Tests.Expect("(null)|(n|(null)", "%ls|%.2w16s|%w32s", static_cast<wchar_t *>(nullptr),
                 static_cast<char16_t *>(nullptr), static_cast<char32_t *>(nullptr));

    // Shift each character size across the conversion batches and the callback chunks.
    for (int Lead = 0; Lead < 8; ++Lead)
    {
        std::u16string Wide(Lead, u'x');
        std::u32string Wider(Lead, U'x');
        std::vector<std::string> Pieces(Lead, "x");
        std::string Expected(Lead, 'x');
        for (int Index = 0; Index < 40; ++Index)
        {
            Wide += u"\u00e9\u20ac\U0001F600z";
            Wider += U"\u00e9\u20ac\U0001F600z";
            for (std::string const &Piece : { Acute, Euro, Grin, std::string("z") })
            {
                Pieces.push_back(Piece);
                Expected += Piece;
            }
        }
        Tests.Expect(Expected + "|" + Expected, "%w16s|%w32s", Wide.c_str(), Wider.c_str());
        stb_sprintf_utf16slice const WideView = { Wide.data(), Wide.size() };
        stb_sprintf_utf32slice const WiderView = { Wider.data(), Wider.size() };
        Tests.Expect(Expected + "|" + Expected, "%w16v|%w32v", WideView, WiderView);
        for (int Limit = 0; Limit <= 90; ++Limit)
        {
            std::string Kept;
            for (std::string const &Piece : Pieces)
            {
                if (Kept.size() + Piece.size() > static_cast<size_t>(Limit))
                {
                    break;
                }
                Kept += Piece;
            }
            std::string const Padding(Limit + 2 - Kept.size(), ' ');
            Tests.Expect(Kept + "!" + Padding + Kept + "|" + Kept + Padding, "%.*w16s!%*.*w32s|%-*.*w16s", Limit, Wide.c_str(),
                         Limit + 2, Limit, Wider.c_str(), Limit + 2, Limit, Wide.c_str());
        }
    }

    // A wide slice counts elements, keeps zeros and reads nothing past its end,
    // here leaving half of a surrogate pair.
    stb_sprintf_wideslice const Platform = { L"h\u00e9llo", 3 };
    stb_sprintf_utf16slice const Pair = { u"a\u20ac\U0001F600z", 4 };
    stb_sprintf_utf16slice const HalfPair = { u"a\u20ac\U0001F600z", 3 };
    stb_sprintf_utf32slice const Points = { U"a\u20ac\U0001F600z", 3 };
    Tests.Expect("h" + Acute + "l|a" + Euro + Grin + "|a" + Euro + Replacement + "|a" + Euro + Grin,
                 "%lv|%w16v|%w16v|%w32v", Platform, Pair, HalfPair, Points);
    char16_t const Zeros[] = { u'a', 0, u'b', 0 };
    char32_t const WideZeros[] = { 0, U'\u20ac' };
    stb_sprintf_utf16slice const ZeroView = { Zeros, 4 };
    stb_sprintf_utf32slice const WideZeroView = { WideZeros, 2 };
    Tests.Expect(std::string("a\0b\0|\0", 6) + Euro + "!", "%w16v|%w32v!", ZeroView, WideZeroView);
    stb_sprintf_utf16slice const Short = { u"a\u20ac", 2 };
    stb_sprintf_utf32slice const ShortPoints = { U"a\u20ac", 2 };
    Tests.Expect("  a" + Euro + "|a   |a" + Euro + "  |00a" + Euro, "%6w16v|%-4.3w16v|%-6.4w32v|%06w32v", Short, Short,
                 ShortPoints, ShortPoints);
    stb_sprintf_wideslice const Empty = { nullptr, 0 };
    stb_sprintf_utf16slice const NoElements = { u"x", 0 };
    Tests.Expect("[][]", "[%lv][%w16v]", Empty, NoElements);
    Tests.Expect("1 a" + Euro + " 2 hel 2.5 a" + Euro + " 3", "%d %w16v %d %.3v %g %w32v %lld", 1, Short, 2,
                 MakeSlice("hello", 5), 2.5, ShortPoints, 3LL);

    // A stopped callback must not reach the following %n from the padding or from the text.
    std::u16string const Long(3 * STB_SPRINTF_MIN + 5, u'a');
    int After = -1;
    Tests.ExpectFirstChunk(std::string(STB_SPRINTF_MIN, 'a'), "%w16s%n", Long.c_str(), &After);
    Tests.ExpectFirstChunk(std::string(STB_SPRINTF_MIN, ' '), "%*w16s%n", STB_SPRINTF_MIN + 5, u"z", &After);
    Tests.Require(After == -1, "early stop inside wide text");
}
#endif

// Check a value at one decision in the decimal conversion, and the doubles on either side of it.
void CheckFloatEdge(TestCases &Tests, double Edge)
{
    constexpr double Largest = std::numeric_limits<double>::max();
    for (double Value : { std::nextafter(Edge, 0.0), Edge, std::nextafter(Edge, Largest), -Edge })
    {
        const Decimal Exact = ExactDecimal(Value);
        // Around the last place that %f computes: one short of 18 digits, exactly 18, and one filled with zero.
        std::vector<int> Places = { 0, 1, 2, 3, 6, 9, 20, 25 };
        for (int Place = 16 - Exact.Exponent; Place <= 18 - Exact.Exponent; ++Place)
        {
            if (Place >= 0 && Place <= 345)
            {
                Places.push_back(Place);
            }
        }
        for (int Precision : Places)
        {
            Tests.ExpectDecimal(Exact, 'f', Precision, false, Value);
        }
        for (int Precision : { 0, 1, 2, 5, 15, 16, 17, 18, 20 })
        {
            Tests.ExpectDecimal(Exact, 'e', Precision, false, Value);
        }
        for (int Precision : { 0, 1, 2, 6, 16, 17, 18, 19, 25 })
        {
            Tests.ExpectDecimal(Exact, 'g', Precision, false, Value);
        }
        Tests.ExpectDecimal(Exact, 'g', 6, true, Value);
        Tests.ExpectDecimal(Exact, 'g', 19, true, Value);
        Tests.ExpectDecimal(Exact, 'f', 0, true, Value);
        Tests.ExpectDecimal(Exact, 'e', 0, true, Value);
    }
}

void TestFloatEdges(TestCases &Tests)
{
    // The expected text comes from the exact value, so first see that the C library prints one.
    const Decimal Tenth = ExactDecimal(0.1);
    const Decimal Smallest = ExactDecimal(std::numeric_limits<double>::denorm_min());
    const Decimal Wide = ExactDecimal(0x1p85);
    Tests.Require(Tenth.Digits == "1000000000000000055511151231257827021181583404541015625" && Tenth.Exponent == -1,
                  "exact digits of 0.1 from the C library");
    Tests.Require(Smallest.Digits.size() == 751 && Smallest.Digits.compare(0, 18, "494065645841246544") == 0 &&
                  Smallest.Digits.back() == '5' && Smallest.Exponent == -324, "exact digits of the least subnormal");
    Tests.Require(Wide.Digits == "38685626227668133590597632" && Wide.Exponent == 25, "exact digits of 2^85");

    // Powers of ten: the decade estimate, the choice of notation for %g, and the
    // switch between the exact multipliers and the table at 10^0 and 10^19.
    char Text[16];
    for (int Power = -30; Power <= 30; ++Power)
    {
        std::snprintf(Text, sizeof(Text), "1e%d", Power);
        CheckFloatEdge(Tests, std::strtod(Text, nullptr));
    }
    // Powers of two: a new binary exponent, where the decade estimate can step.
    for (int Exponent = -12; Exponent <= 66; ++Exponent)
    {
        CheckFloatEdge(Tests, std::ldexp(1.0, Exponent));
    }
    // Exact halves of a printed digit, which go to the even digit. 2^-26 and 2^-27
    // are halves of the eighteenth digit, where the table supplies the multiplier.
    for (double Tie : { 0.5, 1.5, 2.5, 0.25, 0.75, 0.125, 0.375, 0.0625, 9.5, 14.75, 15.0, 25.0, 85.0, 95.0, 99.5, 999.5,
                        999999.5, 2.5e20, 3.5e20, 1.5e22, 0x1p-26, 0x1p-27 })
    {
        CheckFloatEdge(Tests, Tie);
    }
    // Rounding that carries into the next decade, and into the other notation for %g.
    for (double Carry : { 9.999999, 0.9999995, 99999.95, 0.00099995, 0.00009999995, 1e23, 0.99999999999999989 })
    {
        CheckFloatEdge(Tests, Carry);
    }
    // Small values for %f: half of the last place, and too small to reach it.
    for (double Small : { 0.05, 0.005, 0.0005, 0.024, 0.0025, 5e-7, 1e-7, 1e-300 })
    {
        CheckFloatEdge(Tests, Small);
    }
    // Large values for %f: more integer digits than are computed.
    for (double Large : { 0x1p53, 0x1p63, 0x1p64, 0x1p85, 1e100 })
    {
        CheckFloatEdge(Tests, Large);
    }
    // The ends of the range, and the step from subnormal to normal.
    for (double End : { std::numeric_limits<double>::denorm_min(), 0x0.fffffffffffffp-1022,
                        std::numeric_limits<double>::min(), std::numeric_limits<double>::max() })
    {
        CheckFloatEdge(Tests, End);
    }

    // One value in every decade, to use each row and each offset of the table.
    for (int Power = -323; Power <= 307; ++Power)
    {
        std::snprintf(Text, sizeof(Text), "7.5e%d", Power);
        const double Value = std::strtod(Text, nullptr);
        const Decimal Exact = ExactDecimal(Value);
        Tests.ExpectDecimal(Exact, 'e', 16, false, Value);
        Tests.ExpectDecimal(Exact, 'e', 17, false, Value);
        Tests.ExpectDecimal(Exact, 'g', 17, false, Value);
    }
}

template <class... Fields>
std::string Printed(const std::string &Format, Fields... Values)
{
    char Text[Capacity];
    const int Length = stbsp_snprintf(Text, sizeof(Text), Format.c_str(), Values...);
    return std::string(Text, static_cast<size_t>(std::max(std::min(Length, Capacity - 1), 0)));
}

// 'Format' must print what 'Reference' prints from the same arguments. The
// reference forms are themselves checked against the C library or fixed text.
template <class... Fields>
void ExpectSame(TestCases &Tests, const std::string &Reference, const std::string &Format, Fields... Values)
{
    Tests.Expect(Printed(Reference, Values...), Format.c_str(), Values...);
}

// Every selection from 'Flags', in the order given.
std::vector<std::string> FlagSets(const std::string &Flags)
{
    std::vector<std::string> Sets;
    for (unsigned Chosen = 0; Chosen < (1u << Flags.size()); ++Chosen)
    {
        std::string Set;
        for (size_t Index = 0; Index < Flags.size(); ++Index)
        {
            if (Chosen & (1u << Index))
            {
                Set += Flags[Index];
            }
        }
        Sets.push_back(Set);
    }
    return Sets;
}

struct LengthForm
{
    const char *Name;
    const char *Same; // A C99 length that reads the same argument, or null for the C99 lengths themselves.
    size_t Bytes;
};

constexpr LengthForm IntegerLengths[] =
{
    { "", nullptr, sizeof(int) },
    { "hh", nullptr, 1 },
    { "h", nullptr, 2 },
    { "l", nullptr, sizeof(long) },
    { "ll", nullptr, sizeof(long long) },
    { "j", nullptr, sizeof(intmax_t) },
    { "z", nullptr, sizeof(size_t) },
    { "t", nullptr, sizeof(ptrdiff_t) },
    { "I", "z", sizeof(void *) },
    { "I32", "", 4 },
    { "I64", "ll", 8 },
    { "w8", "hh", 1 },
    { "w16", "h", 2 },
    { "w32", "", 4 },
    { "w64", "ll", 8 },
    { "L", "", sizeof(int) },
};

constexpr long long IntegerSeeds[] = { 0, 1, -1, 10, 255, -4567, 0x7fff, 0x8000, 0x7fffffff, -0x7fffffffLL - 1,
                                       0x123456789abcdef0LL, -0x123456789abcdef0LL };

// An argument narrower than long long is passed as an int, as the default promotions pass it.
template <class Check>
void WithInteger(size_t Bytes, long long Seed, Check &&Run)
{
    if (Bytes == sizeof(long long))
    {
        Run(Seed);
    }
    else
    {
        Run(static_cast<int>(Seed));
    }
}

// One argument of each kind, for every conversion that prints one.
template <class Check>
void WithEachConversion(Check &&Run)
{
    static const char Text[] = "hello";
    for (char Conversion : std::string("diuoxXbB"))
    {
        for (int Value : { 0, 1234567, -123456789 })
        {
            Run(Conversion, Value);
        }
    }
    for (char Conversion : std::string("fFeEgGaA"))
    {
        for (double Value : { 0.0, 0.000123456, -1234567.891, std::numeric_limits<double>::infinity() })
        {
            Run(Conversion, Value);
        }
    }
    Run('c', static_cast<int>('x'));
    Run('s', static_cast<const char *>(Text));
    Run('v', MakeSlice(Text, 5));
    Run('p', static_cast<void *>(const_cast<char *>(Text)));
    Run('p', static_cast<void *>(nullptr));
}

// The C rules for an unsigned conversion, applied to binary digits.
std::string BinaryField(unsigned long long Value, bool bUpper, const std::string &Flags, int Width, int Precision)
{
    std::string Digits;
    for (unsigned long long Rest = Value; Rest; Rest >>= 1)
    {
        Digits.insert(Digits.begin(), static_cast<char>('0' + (Rest & 1)));
    }
    if (Precision < 0 && Digits.empty())
    {
        Digits = "0";
    }
    if (Precision > static_cast<int>(Digits.size()))
    {
        Digits.insert(0, Precision - Digits.size(), '0');
    }
    const bool bLeft = Flags.find('-') != std::string::npos;
    const std::string Prefix = (Flags.find('#') != std::string::npos && Value) ? (bUpper ? "0B" : "0b") : "";
    const size_t Used = Prefix.size() + Digits.size();
    if (!bLeft && Precision < 0 && Flags.find('0') != std::string::npos && Used < static_cast<size_t>(Width))
    {
        Digits.insert(0, Width - Used, '0');
    }
    std::string Field = Prefix + Digits;
    if (Field.size() < static_cast<size_t>(Width))
    {
        Field.insert(bLeft ? Field.size() : 0, Width - Field.size(), ' ');
    }
    return Field;
}

// What an upper-case conversion prints, from what its lower-case conversion printed.
// %F, %E and %G change only the exponent letter and the words for infinity and
// not-a-number: a metric suffix keeps its case.
std::string UpperCased(std::string Text, char Conversion)
{
    const bool bAll = Conversion == 'X' || Conversion == 'A' || Conversion == 'B';
    for (size_t Index = 0; Index < Text.size(); ++Index)
    {
        const bool bWord = Text.compare(Index, 3, "inf") == 0 || Text.compare(Index, 3, "nan") == 0;
        if (bAll)
        {
            Text[Index] = static_cast<char>(std::toupper(static_cast<unsigned char>(Text[Index])));
        }
        else if (bWord)
        {
            Text.replace(Index, 3, Text[Index] == 'i' ? "INF" : "NAN");
        }
        else if (Text[Index] == 'e' && Index + 1 < Text.size() && (Text[Index + 1] == '+' || Text[Index + 1] == '-'))
        {
            Text[Index] = 'E';
        }
    }
    return Text;
}

// A numeric field as C lays it out, from the text printed with no flags and no
// width: the sign, then 'Prefix' characters, then any zeros, then the rest.
std::string LaidOut(const std::string &Plain, const std::string &Flags, int Width, size_t Prefix, bool bMayFillZeros)
{
    const bool bNegative = !Plain.empty() && Plain[0] == '-';
    const std::string Sign = bNegative ? "-" : Flags.find('+') != std::string::npos ? "+" :
                             Flags.find(' ') != std::string::npos ? " " : "";
    const bool bLeft = Flags.find('-') != std::string::npos;
    std::string Field = Sign + Plain.substr(bNegative ? 1 : 0);
    if (Field.size() < static_cast<size_t>(Width))
    {
        const size_t Fill = Width - Field.size();
        if (!bLeft && bMayFillZeros && Flags.find('0') != std::string::npos)
        {
            Field.insert(Sign.size() + Prefix, Fill, '0');
        }
        else
        {
            Field.insert(bLeft ? Field.size() : 0, Fill, ' ');
        }
    }
    return Field;
}

void CompareIntegerForms(TestCases &Tests, char Conversion, const std::string &Flags)
{
    for (const LengthForm &Length : IntegerLengths)
    {
        if (Length.Same)
        {
            continue;
        }
        for (long long Seed : IntegerSeeds)
        {
            WithInteger(Length.Bytes, Seed, [&](auto Value)
            {
                for (const char *Precision : { "", ".", ".0", ".5" })
                {
                    for (const char *Width : { "", "12", "26" })
                    {
                        Tests.Compare(("%" + Flags + Width + Precision + Length.Name + Conversion).c_str(), Value);
                    }
                }
                const std::string Star = "%" + Flags + "*.*" + Length.Name + Conversion;
                for (int Width : { 12, -12 })
                {
                    for (int Precision : { -1, 5 })
                    {
                        Tests.Compare(Star.c_str(), Width, Precision, Value);
                    }
                }
            });
        }
    }
}

// Every flag, width, precision and length form on every conversion. The forms C
// defines are compared with the C library. Each other form is compared with
// fixed text, with a model of the C rules, or with a form that must print the same.
void TestFormatMatrix(TestCases &Tests)
{
    static const char *const AnyFlags[] = { "", " ", "#", "'", "+", "-", "0", "_", "$", "$$", "$$$", "_$", "'$", "0'",
                                            "+0", "-#", "0$$", "'_$$$", " 0", "-+", "+$", "-$", " $", "#$", "0$",
                                            "+$$", "-$$$", " $$", "#$$$", "+_", " _", "#_", "'$$", "_$$", "-$$",
                                            "0$$$", "+$$$", " $$$", "#$$" };
    static const char *const Shapes[] = { "", "20", ".3", "20.3" };
    const double Infinity = std::numeric_limits<double>::infinity();
    const double Nan = CopyBits<double>(0x7ff8000000000000ULL);

    // Integers as C defines them: '#' has no meaning for decimal, nor a sign for unsigned.
    for (const std::string &Flags : FlagSets("-+ 0"))
    {
        CompareIntegerForms(Tests, 'd', Flags);
        CompareIntegerForms(Tests, 'i', Flags);
    }
    for (const std::string &Flags : FlagSets("-0"))
    {
        CompareIntegerForms(Tests, 'u', Flags);
    }
    for (const std::string &Flags : FlagSets("-0#"))
    {
        CompareIntegerForms(Tests, 'o', Flags);
        CompareIntegerForms(Tests, 'x', Flags);
        CompareIntegerForms(Tests, 'X', Flags);
    }

    // Binary follows the same rules, from the bits of the argument's own width.
    for (const std::string &Flags : FlagSets("-0#"))
    {
        for (const LengthForm &Length : IntegerLengths)
        {
            if (Length.Same)
            {
                continue;
            }
            for (long long Seed : IntegerSeeds)
            {
                const unsigned long long Mask = Length.Bytes == 8 ? ~0ULL : (1ULL << (Length.Bytes * 8)) - 1;
                const unsigned long long Bits = static_cast<unsigned long long>(Seed) & Mask;
                WithInteger(Length.Bytes, Seed, [&](auto Value)
                {
                    for (int Precision : { -1, 0, 9 })
                    {
                        for (int Width : { 0, 12, 70 })
                        {
                            const std::string Shape = (Width ? std::to_string(Width) : "") +
                                                      (Precision < 0 ? "" : "." + std::to_string(Precision));
                            Tests.Expect(BinaryField(Bits, false, Flags, Width, Precision),
                                         ("%" + Flags + Shape + Length.Name + "b").c_str(), Value);
                            Tests.Expect(BinaryField(Bits, true, Flags, Width, Precision),
                                         ("%" + Flags + Shape + Length.Name + "B").c_str(), Value);
                        }
                    }
                });
            }
        }
    }

    // The lengths outside C99 read the same argument as a C99 length does.
    for (char Conversion : std::string("diuoxXbB"))
    {
        for (const LengthForm &Length : IntegerLengths)
        {
            if (!Length.Same)
            {
                continue;
            }
            for (const char *Flags : { "", "-", "0", "#", "+", "'" })
            {
                for (const char *Shape : Shapes)
                {
                    for (long long Seed : IntegerSeeds)
                    {
                        WithInteger(Length.Bytes, Seed, [&](auto Value)
                        {
                            ExpectSame(Tests, std::string("%") + Flags + Shape + Length.Same + Conversion,
                                       std::string("%") + Flags + Shape + Length.Name + Conversion, Value);
                        });
                    }
                }
            }
        }
    }

    // Floats as C defines them. The C library's %a digits and its text for a
    // non-finite value with '#' vary, so those are checked further down.
    for (const std::string &Flags : FlagSets("-+ 0#"))
    {
        for (char Conversion : std::string("fFeEgG"))
        {
            for (double Value : { 0.0, -0.0, 1.0, -1.5, 0.1, 123456.789, -9.9995, 1e-5, 1e20, 123456789012.0, Infinity,
                                  -Infinity, Nan })
            {
                if (!std::isfinite(Value) && Flags.find('#') != std::string::npos)
                {
                    continue;
                }
                for (const char *Length : { "", "l" })
                {
                    for (const char *Precision : { "", ".", ".0", ".3", ".10" })
                    {
                        for (const char *Width : { "", "14" })
                        {
                            Tests.Compare(("%" + Flags + Width + Precision + Length + Conversion).c_str(), Value);
                        }
                    }
                    const std::string Star = "%" + Flags + "*.*" + Length + Conversion;
                    for (int Width : { 14, -14 })
                    {
                        for (int Precision : { -1, 3 })
                        {
                            Tests.Compare(Star.c_str(), Width, Precision, Value);
                        }
                    }
                }
            }
        }
    }

    // Text as C defines it. C gives '0' no meaning for text: it pads with zeros here.
    for (const char *Flags : { "", "-" })
    {
        for (const char *Width : { "", "3", "12" })
        {
            Tests.Compare((std::string("%") + Flags + Width + "c").c_str(), 'x');
            for (const char *Precision : { "", ".", ".0", ".3", ".10" })
            {
                for (const char *Text : { "", "hello", "a longer string" })
                {
                    const std::string Shape = std::string(Flags) + Width + Precision;
                    Tests.Compare(("%" + Shape + "s").c_str(), Text);
                    const stb_sprintf_stringslice Slice = MakeSlice(Text, std::strlen(Text));
                    Tests.Expect(Printed("%" + Shape + "s", Text), ("%" + Shape + "v").c_str(), Slice);
                    if (Flags[0])
                    {
                        // Left-justified text is padded with spaces.
                        ExpectSame(Tests, "%" + Shape + "s", "%0" + Shape + "s", Text);
                    }
                    else
                    {
                        // None of these texts begins with a space, so the leading spaces are the padding.
                        std::string Padded = Printed("%" + Shape + "s", Text);
                        const size_t Fill = std::min(Padded.find_first_not_of(' '), Padded.size());
                        std::fill(Padded.begin(), Padded.begin() + Fill, '0');
                        Tests.Expect(Padded, ("%0" + Shape + "s").c_str(), Text);
                    }
                    Tests.Expect(Printed("%0" + Shape + "s", Text), ("%0" + Shape + "v").c_str(), Slice);
                }
            }
        }
    }
    Tests.Expect("0000x|x    |x", "%05c|%-05c|%0c", 'x', 'x', 'x');

#ifndef STB_SPRINTF_NOWIDE
    // Wide text that is all ASCII prints as the same narrow text does.
    for (const char *Flags : { "", "-", "0", "+", " ", "#", "'", "_", "$" })
    {
        for (const char *Shape : { "", "9", ".3", "9.3" })
        {
            const std::string Narrow = Printed(std::string("%") + Flags + Shape + "s", "hello");
            const stb_sprintf_wideslice Wide = { L"hello", 5 };
            const stb_sprintf_utf16slice Wide16 = { u"hello", 5 };
            const stb_sprintf_utf32slice Wide32 = { U"hello", 5 };
            Tests.Expect(Narrow, (std::string("%") + Flags + Shape + "ls").c_str(), L"hello");
            Tests.Expect(Narrow, (std::string("%") + Flags + Shape + "w16s").c_str(), u"hello");
            Tests.Expect(Narrow, (std::string("%") + Flags + Shape + "w32s").c_str(), U"hello");
            Tests.Expect(Narrow, (std::string("%") + Flags + Shape + "lv").c_str(), Wide);
            Tests.Expect(Narrow, (std::string("%") + Flags + Shape + "w16v").c_str(), Wide16);
            Tests.Expect(Narrow, (std::string("%") + Flags + Shape + "w32v").c_str(), Wide32);
        }
        for (const char *Width : { "", "9" })
        {
            const std::string Narrow = Printed(std::string("%") + Flags + Width + "c", 'x');
            Tests.Expect(Narrow, (std::string("%") + Flags + Width + "lc").c_str(), L'x');
            Tests.Expect(Narrow, (std::string("%") + Flags + Width + "w16c").c_str(), u'x');
            Tests.Expect(Narrow, (std::string("%") + Flags + Width + "w32c").c_str(), U'x');
        }
    }
#endif

    // %i prints as %d does, and an upper-case conversion as its lower-case one.
    for (const char *Flags : AnyFlags)
    {
        for (const char *Shape : Shapes)
        {
            const std::string Head = std::string("%") + Flags + Shape;
            for (long long Seed : IntegerSeeds)
            {
                ExpectSame(Tests, Head + "d", Head + "i", static_cast<int>(Seed));
                ExpectSame(Tests, Head + "lld", Head + "lli", Seed);
                for (const char *Pair : { "xX", "bB" })
                {
                    Tests.Expect(UpperCased(Printed(Head + Pair[0], static_cast<int>(Seed)), Pair[1]), (Head + Pair[1]).c_str(),
                                 static_cast<int>(Seed));
                    Tests.Expect(UpperCased(Printed(Head + "ll" + Pair[0], Seed), Pair[1]), (Head + "ll" + Pair[1]).c_str(), Seed);
                }
            }
            for (double Value : { 0.0, -0.0, 0.000123456, 999.5, -1234567.891, 1e15, 6.02214076e23, Infinity, -Infinity, Nan })
            {
                for (const char *Pair : { "fF", "eE", "gG", "aA" })
                {
                    Tests.Expect(UpperCased(Printed(Head + Pair[0], Value), Pair[1]), (Head + Pair[1]).c_str(), Value);
                }
            }
        }
    }

    WithEachConversion([&](char Conversion, auto Value)
    {
        const std::string Kind(1, Conversion);
        const bool bInteger = std::strchr("diuoxXbB", Conversion) != nullptr;
        const bool bText = std::strchr("csv", Conversion) != nullptr;

        // A flag with no meaning for the conversion changes nothing, wherever it stands.
        const char *Unused = "";
        if (std::strchr("di", Conversion))
        {
            Unused = "#_";
        }
        else if (Conversion == 'u')
        {
            Unused = "+ #_";
        }
        else if (std::strchr("oxXbB", Conversion))
        {
            Unused = "+ _$";
        }
        else if (Conversion == 'p')
        {
            Unused = "+ #_$";
        }
        else if (std::strchr("eEgGaA", Conversion))
        {
            Unused = "_$";
        }
        else if (std::strchr("fF", Conversion))
        {
            Unused = "_";
        }
        else if (bText)
        {
            Unused = "+ #'_$";
        }
        for (const char *Flag = Unused; *Flag; ++Flag)
        {
            for (const char *Base : { "", "-", "0", "+", " ", "#", "'" })
            {
                for (const char *Shape : Shapes)
                {
                    const std::string Reference = std::string("%") + Base + Shape + Kind;
                    ExpectSame(Tests, Reference, std::string("%") + *Flag + Base + Shape + Kind, Value);
                    ExpectSame(Tests, Reference, std::string("%") + Base + *Flag + Shape + Kind, Value);
                    if (*Flag == '$')
                    {
                        ExpectSame(Tests, Reference, std::string("%$$") + Base + Shape + Kind, Value);
                        ExpectSame(Tests, Reference, std::string("%$$$") + Base + Shape + Kind, Value);
                        ExpectSame(Tests, Reference, std::string("%_$") + Base + Shape + Kind, Value);
                        ExpectSame(Tests, Reference, std::string("%_$$") + Base + Shape + Kind, Value);
                        ExpectSame(Tests, Reference, std::string("%_$$$") + Base + Shape + Kind, Value);
                    }
                }
            }
        }

        // A length with no meaning for the conversion changes nothing. Before
        // text, l, w16 and w32 name wide text instead.
        if (!bInteger)
        {
            for (const LengthForm &Length : IntegerLengths)
            {
                const bool bWide = Length.Name[0] == 'l' && !Length.Name[1];
                if (!Length.Name[0] || (bText && (bWide || !std::strcmp(Length.Name, "w16") || !std::strcmp(Length.Name, "w32"))))
                {
                    continue;
                }
                for (const char *Head : { "%", "%-20", "%020.3", "%+.0" })
                {
                    ExpectSame(Tests, Head + Kind, Head + std::string(Length.Name) + Kind, Value);
                }
            }
        }

        // The order of the flags, and a flag given twice, change nothing.
        for (const std::string &Flags : FlagSets("-+ 0#'"))
        {
            const std::string Twice = Flags + Flags;
            ExpectSame(Tests, "%" + Flags + "20" + Kind, "%" + std::string(Flags.rbegin(), Flags.rend()) + "20" + Kind, Value);
            ExpectSame(Tests, "%" + Flags + "20.3" + Kind, "%" + Twice + "20.3" + Kind, Value);
        }

        // A width or precision from the arguments acts as the same number in the
        // format: a negative width left-justifies, a negative precision is none.
        for (const char *Flags : { "", "-", "0", "+", "#" })
        {
            const std::string Head = std::string("%") + Flags;
            Tests.Expect(Printed(Head + "17" + Kind, Value), (Head + "*" + Kind).c_str(), 17, Value);
            Tests.Expect(Printed(Head + "-17" + Kind, Value), (Head + "*" + Kind).c_str(), -17, Value);
            Tests.Expect(Printed(Head + ".4" + Kind, Value), (Head + ".*" + Kind).c_str(), 4, Value);
            Tests.Expect(Printed(Head + ".0" + Kind, Value), (Head + ".*" + Kind).c_str(), 0, Value);
            Tests.Expect(Printed(Head + Kind, Value), (Head + ".*" + Kind).c_str(), -1, Value);
            Tests.Expect(Printed(Head + "17.4" + Kind, Value), (Head + "*.*" + Kind).c_str(), 17, 4, Value);
            Tests.Expect(Printed(Head + "-17" + Kind, Value), (Head + "*.*" + Kind).c_str(), -17, -4, Value);

            // A point with no digits is a precision of zero.
            ExpectSame(Tests, Head + ".0" + Kind, Head + "." + Kind, Value);
            ExpectSame(Tests, Head + "17.0" + Kind, Head + "17." + Kind, Value);
        }
    });

    // %a and %A lay out their field as the other conversions do.
    for (const std::string &Flags : FlagSets("-+ 0"))
    {
        for (double Value : { 0.0, -0.0, 1.0, -1.5, 0.1, 6.02214076e23, Infinity, -Infinity, Nan })
        {
            for (const char *Precision : { "", ".0", ".3" })
            {
                // Zeros follow the "0x". A value that is not finite is padded with spaces.
                const std::string Plain = Printed(std::string("%") + Precision + "a", Value);
                for (int Width : { 0, 30 })
                {
                    const std::string Shape = Flags + (Width ? std::to_string(Width) : "") + Precision;
                    Tests.Expect(LaidOut(Plain, Flags, Width, 2, std::isfinite(Value)), ("%" + Shape + "a").c_str(), Value);
                }
            }
        }
    }

    // Metric scaling by powers of 1024, and metric suffixes on unsigned integers.
    Tests.Expect("1.205566 Ki|120.562500 Ki|976.562012 Ki", "%$$f|%$$f|%$$f", 1234.5, 123456.0, 999999.5);
    Tests.Expect("1.177376 Mi|909.494702 Ti|0.500000 ", "%$$f|%$$f|%$$f", 1234567.891, 1e15, 0.5);
    Tests.Expect("4.2 G|3.9 Gi|3.9 G|999 |1.0 k", "%$u|%$$u|%$$$u|%$u|%$u", 4171510507u, 4171510507u, 4171510507u, 999u, 1000u);
    Tests.Expect("18446744.1 T|16777216.0 Ti", "%$llu|%$$llu", ~0ULL, ~0ULL);
    for (const char *Flags : { "", "+", "0", "'", "-" })
    {
        for (const char *Shape : { "", ".0", ".3" })
        {
            const std::string Tail = std::string(Flags) + Shape;
            for (long long Value : { 0LL, 999LL, 1000LL, 1023LL, 1024LL, 999949LL, 999950LL, 1048575LL, 1048576LL, 123456789012345LL,
                                     -1LL, -1000LL, -999950LL, -1048576LL })
            {
                // "_" takes out the one space, and the JEDEC suffix is the binary one without its "i".
                std::string Spaced = Printed("%$" + Tail + "lld", Value);
                Spaced.erase(Spaced.rfind(' '), 1);
                Tests.Expect(Spaced, ("%_$" + Tail + "lld").c_str(), Value);
                std::string Binary = Printed("%$$" + Tail + "lld", Value);
                Binary.erase(std::remove(Binary.begin(), Binary.end(), 'i'), Binary.end());
                Tests.Expect(Binary, ("%$$$" + Tail + "lld").c_str(), Value);
                if (Value >= 0 && Flags[0] != '+')
                {
                    // An unsigned conversion takes no sign.
                    for (const char *Level : { "$", "$$", "$$$", "_$" })
                    {
                        ExpectSame(Tests, std::string("%") + Level + Tail + "lld", std::string("%") + Level + Tail + "llu", Value);
                    }
                }
                if (Value == static_cast<int>(Value))
                {
                    for (const char *Level : { "$", "$$", "$$$", "_$" })
                    {
                        Tests.Expect(Printed(std::string("%") + Level + Tail + "lld", Value),
                                     (std::string("%") + Level + Tail + "d").c_str(), static_cast<int>(Value));
                    }
                }
            }
            for (double Value : { 0.0, 0.5, 999.0, 1234.5, 999999.5, 1048576.0, 1e15, -1234567.891 })
            {
                std::string Spaced = Printed("%$" + Tail + "f", Value);
                Spaced.erase(Spaced.rfind(' '), 1);
                Tests.Expect(Spaced, ("%_$" + Tail + "f").c_str(), Value);
                std::string Binary = Printed("%$$" + Tail + "f", Value);
                Binary.erase(std::remove(Binary.begin(), Binary.end(), 'i'), Binary.end());
                Tests.Expect(Binary, ("%$$$" + Tail + "f").c_str(), Value);
            }
        }
    }

    // The other flags lay out a metric field as they do any number. A metric
    // integer has no alternate form; "#" keeps the point of a metric float.
    Tests.Expect("1. k|123. k|0. |1 k", "%#$.0f|%#$.0f|%#$.0f|%$.0f", 1234.5, 123456.0, 0.5, 1234.5);
    for (const std::string &Flags : FlagSets("-+ 0#"))
    {
        const char *const Alternate = Flags.find('#') != std::string::npos ? "#" : "";
        for (const char *Level : { "$", "$$", "$$$", "_$", "_$$", "_$$$" })
        {
            for (const char *Precision : { "", ".0", ".2" })
            {
                for (int Width : { 0, 14 })
                {
                    const std::string Tail = std::string(Level) + (Width ? std::to_string(Width) : "") + Precision;
                    for (long long Value : { 0LL, 999LL, 1000LL, 999950LL, 1048576LL, 123456789012345LL, -1LL, -999950LL })
                    {
                        const std::string Plain = Printed(std::string("%") + Level + Precision + "lld", Value);
                        Tests.Expect(LaidOut(Plain, Flags, Width, 0, true), ("%" + Flags + Tail + "lld").c_str(), Value);
                        if (Value >= 0)
                        {
                            // An unsigned conversion takes no sign.
                            std::string Unsigned = Flags;
                            Unsigned.erase(std::remove(Unsigned.begin(), Unsigned.end(), '+'), Unsigned.end());
                            Unsigned.erase(std::remove(Unsigned.begin(), Unsigned.end(), ' '), Unsigned.end());
                            Tests.Expect(LaidOut(Plain, Unsigned, Width, 0, true), ("%" + Flags + Tail + "llu").c_str(), Value);
                        }
                    }
                    for (double Value : { 0.0, 0.5, 1234.5, 999999.5, 1e15, -1234567.891 })
                    {
                        const std::string Plain = Printed(std::string("%") + Alternate + Level + Precision + "f", Value);
                        Tests.Expect(LaidOut(Plain, Flags, Width, 0, true), ("%" + Flags + Tail + "f").c_str(), Value);
                    }
                }
            }
        }
    }

    // %n stores the count in a target of each length's size, and prints
    // nothing, whatever flags, width or precision come with it.
    for (const LengthForm &Length : IntegerLengths)
    {
        if (!std::strcmp(Length.Name, "L"))
        {
            continue;
        }
        for (const char *Shape : { "", "-+ #0'_$12.5", "$$7.", "$$$.0", "*.*" })
        {
            unsigned char Target[3 * sizeof(long long)];
            std::memset(Target, 0xa5, sizeof(Target));
            void *const Store = Target + sizeof(long long);
            const std::string Format = std::string("abc%") + Shape + Length.Name + "n|";
            const std::string Text = Shape[0] == '*' ? Printed(Format, 12, 5, Store) : Printed(Format, Store);
            unsigned long long Count = 0;
            for (size_t Index = 0; Index < Length.Bytes; ++Index)
            {
                // The count is small, so every byte but one must be zero.
                Count += static_cast<unsigned char *>(Store)[Index];
            }
            bool bKept = true;
            for (size_t Index = 0; Index < sizeof(Target); ++Index)
            {
                const bool bInside = Index >= sizeof(long long) && Index < sizeof(long long) + Length.Bytes;
                bKept = bKept && (bInside || Target[Index] == 0xa5);
            }
            Tests.Require(Text == "abc|" && Count == 3 && bKept, Format.c_str());
        }
    }

    // "%%" prints one '%' whatever stands between the two.
    for (const char *Flags : AnyFlags)
    {
        for (const char *Shape : { "", "20", ".3", "20.3", ".", ".0", "7." })
        {
            Tests.Expect("<%>", (std::string("<%") + Flags + Shape + "%>").c_str());
        }
    }
    for (const std::string &Flags : FlagSets("-+ 0#'_$"))
    {
        Tests.Expect("<%>", ("<%" + Flags + "%>").c_str());
    }
    Tests.Expect("<%>|<%>", "<%*%>|<%*.*%>", 9, 9, 4);
    for (const LengthForm &Length : IntegerLengths)
    {
        Tests.Expect("<%>", (std::string("<%") + Length.Name + "%>").c_str());
    }
}

// nothings/stb tests/test_sprintf.c (public domain or MIT). The mixed-argument
// checks also exercise the argument list as it crosses a callback boundary.
void TestStbExamples(TestCases &Tests)
{
    Tests.Expect("a b     1", "%c %s     %d", 'a', "b", 1);
    Tests.Expect("abc     ", "%-8.3s", "abcdefgh");
    Tests.Expect("+5", "%+2d", 5);
    Tests.Expect("  6", "% 3i", 6);
    Tests.Expect("-7  ", "%-4d", -7);
    Tests.Expect("+0", "%+d", 0);
    Tests.Expect("     00003:     00004", "%10.5d:%10.5d", 3, 4);
    Tests.Expect("-100006789", "%d", -100006789);
    Tests.Expect("20 0020", "%u %04u", 20u, 20u);
    Tests.Expect("12 1e 3C", "%o %x %X", 10u, 30u, 60u);
    Tests.Expect(" 12 1e 3C ", "%3o %2x %-3X", 10u, 30u, 60u);
    Tests.Expect("012 0x1e 0X3C", "%#o %#x %#X", 10u, 30u, 60u);
    Tests.Expect("", "%.0x", 0u);
    Tests.Expect("33 555", "%hi %ld", 33, 555L);
    Tests.Expect("9888777666", "%llu", 9888777666ULL);
    Tests.Expect("-3.000000", "%f", -3.0);
    Tests.Expect("-8.8888888800", "%.10f", -8.88888888);
    Tests.Expect("880.0888888800", "%.10f", 880.08888888);
    Tests.Expect("4.1", "%.1f", 4.1);
    Tests.Expect(" 0", "% .0f", 0.1);
    Tests.Expect("0.00", "%.2f", 1e-4);
    Tests.Expect("-5.20", "%+4.2f", -5.2);
    Tests.Expect("0.0       ", "%-10.1f", 0.0);
    Tests.Expect("0.000001", "%f", 9.09834e-07);
    // More digits than are computed: 18 of them, then zeros.
    Tests.Expect("38685626227668133600000000.0", "%.1f", 0x1p85);
    Tests.ExpectDecimal(ExactDecimal(0x1p85), 'f', 1, false, 0x1p85);
    Tests.Expect("0.000000499999999999999977", "%.24f", 5e-7);
    Tests.Expect("0.000000000000000020000000", "%.24f", 2e-17);
    Tests.Expect("0.0000000100 100000000", "%.10f %.0f", 1e-8, 1e8);
    Tests.Expect("100056789.0", "%.1f", 100056789.0);
    Tests.Expect(" 1.23 %", "%*.*f %%", 5, 2, 1.23);
    Tests.Expect("-3.000000e+00", "%e", -3.0);
    Tests.Expect("4.1E+00", "%.1E", 4.1);
    Tests.Expect("-5.20e+00", "%+4.2e", -5.2);
    Tests.Expect("+0.3 -3", "%+g %+g", 0.3, -3.0);
    Tests.Expect("4", "%.1G", 4.1);
    Tests.Expect("-5.2", "%+4.2g", -5.2);
    Tests.Expect("3e-300", "%g", 3e-300);
    Tests.Expect("1", "%.0g", 1.2);
    Tests.Expect(" 3.7 3.71", "% .3g %.3g", 3.704, 3.706);
    Tests.Expect("2e-315:1e+308", "%g:%g", 2e-315, 1e308);
    Tests.Expect("0x1.fedcbap+98", "%a", 0x1.fedcbap+98);
    Tests.Expect("0x1.999999999999a0p-4", "%.14a", 0.1);
    Tests.Expect("0x1.0p-1022", "%.1a", 0x1.ffp-1023);
    char Buffer[100];
    int Length = stbsp_snprintf(Buffer, 100, " %s     %d", "b", 123);
    Tests.Require(Length == 10 && std::strcmp(Buffer, " b     123") == 0, "snprintf basic");
    Length = stbsp_snprintf(Buffer, 100, "%f", 0x1p75);
    Tests.Require(Length == 30 && std::strncmp(Buffer, "37778931862957161709568.000000", 17) == 0, "2^75");
    Length = stbsp_snprintf(Buffer, 10, "number %f", 123.456789);
    Tests.Require(Length == 17 && std::strcmp(Buffer, "number 12") == 0, "snprintf partial number");
    Tests.Expect("1,200,000", "%'d", 1200000);
    Tests.Expect("-100,006,789", "%'d", -100006789);
    Tests.Expect("9,888,777,666", "%'lld", 9888777666LL);
    Tests.Expect("200,000,000.000000", "%'18f", 2e8);
    Tests.Expect("100,056,789", "%'.0f", 100056789.0);
    Tests.Expect("100,056,789.0", "%'.1f", 100056789.0);
    Tests.Expect("000,001,200,000", "%'015d", 1200000);
    Tests.Expect("(null)|(nu|  (null)", "%s|%.3s|%8s", static_cast<char *>(nullptr), static_cast<char *>(nullptr),
                 static_cast<char *>(nullptr));
    Tests.Expect("123,4abc:", "%'x:", 0x1234abcu);
    Tests.Expect("100000000", "%b", 256u);
    Tests.Expect("0b10 0B11", "%#b %#B", 2u, 3u);
    Tests.Expect("2 3 4", "%I64d %I32d %Id", 2LL, 3, static_cast<intptr_t>(4));
    Tests.Expect("1.0k 2.54 M", "%$_d %$.2d", 1000, 2536000);
    Tests.Expect("2.42 Mi 2.4 M", "%$$.2d %$$$d", 2536000, 2536000);
}

int PrintToLimit(char *Out, size_t Limit, const char *Format, ...)
{
    int (*const PrintV)(char *, size_t, const char *, va_list) = stbsp_vsnprintf;
    va_list Args;
    va_start(Args, Format);
    const int Length = PrintV(Out, Limit, Format, Args);
    va_end(Args);
    return Length;
}

// References are to https://github.com/nothings/stb_sprintf/issues/ .
void TestIssueCases(TestCases &Tests)
{
    const double Infinity = std::numeric_limits<double>::infinity();
    const double Nan = CopyBits<double>(0x7ff8000000000000ULL);
    if (Tests.WantsIssue(4))
    {
        char Text[] = "ok";
        const int Length = stbsp_snprintf(Text + 2, 0, "7 chars");
        Tests.Require(Length == 7 && std::memcmp(Text, "ok", 3) == 0, "#4 zero-length append");
    }
    if (Tests.WantsIssue(5))
    {
        // Use /fsanitize=address or -fsanitize=address to check the exact object bounds.
        alignas(4) const char Empty[] = "";
        alignas(4) const char Word[] = "abcd";
        alignas(4) const char Field[] = { 'a', 'b', 'c', 'd', 'e' };
        alignas(4) const char Format[] = "%s!";
        alignas(4) const char Bounded[] = "%.*s   ";
        Tests.Expect("!", Format, Empty);
        Tests.Expect("abcd!", Format, Word);
        Tests.Expect("bcd!", Format, Word + 1);
        Tests.Expect("abcde   ", Bounded, 5, Field);
        Tests.Expect("   ", Bounded, 0, Field);

        alignas(8) char Bytes[24];
        std::memset(Bytes, 0x81, sizeof(Bytes));
        Tests.Expect(std::string(Bytes, sizeof(Bytes)), "%.24s", Bytes);
        for (int End = 23; End >= 8; --End)
        {
            Bytes[End] = '\0';
            for (int Start = 0; Start < 8; ++Start)
            {
                Tests.Expect(std::string(Bytes + Start, End - Start), "%s", Bytes + Start);
            }
        }
    }
    if (Tests.WantsIssue(8))
    {
        Tests.Expect("100 1,234,567 1,234.50", "%'d %'d %'.2f", 100, 1234567, 1234.5);
    }
    if (Tests.WantsIssue(9))
    {
#if STB_SPRINTF_MIN >= 4
        // Leave one byte free just before or after the implied zeros, then at a field boundary.
        const std::string Padding(STB_SPRINTF_MIN - 4, ' ');
        Tests.ExpectFirstChunk(Padding + "x0.0", "%*s%.6f", STB_SPRINTF_MIN - 3, "x", 0.000125);
        Tests.ExpectFirstChunk(Padding + "123,", "%s%'.0f", Padding.c_str(), 123000.0);
        Tests.ExpectFirstChunk(Padding + "0.01", "%s%.4f", Padding.c_str(), 0.0125);
        Tests.ExpectFirstChunk(Padding + "0.0", "%s%.1f%c", Padding.c_str(), 0.000125, '!');

        // The complete field, including its prefix or leading fractional zeros, exceeds INT_MAX.
        Tests.ExpectFirstChunk(Padding + "0x00", "%s%#.2147483647x", Padding.c_str(), 1u);
        Tests.ExpectFirstChunk(Padding + "0.01", "%s%#.*g", Padding.c_str(), std::numeric_limits<int>::max(), 0.01);
#endif

        const double Largest = std::numeric_limits<double>::max();
        char Digits[310];
        const int Count = stbsp_snprintf(Digits, sizeof(Digits), "%.0f", Largest);
        Tests.Require(Count == 309 && Digits[309] == '\0' && std::memcmp(Digits, "17976931348623157", 17) == 0,
                      "largest fixed-point magnitude");
        if (Count == 309)
        {
            // Check grouping and field widths independently of the converter's low digits.
            std::string Grouped(Digits, Count);
            for (int Pos = Count - 3; Pos > 0; Pos -= 3)
            {
                Grouped.insert(Pos, 1, ',');
            }
            Tests.Expect("<-" + Grouped + ".00   >", "<%-'418.2f>", -Largest);
            Tests.Expect(Grouped + ".0", "%#'.310g", Largest);
        }
        Tests.Expect("0." + std::string(323, '0') + "5", "%'.324f", 0x1p-1074);
        Tests.Expect("0." + std::string(323, '0'), "%.323f", 0x1p-1074);
        Tests.Compare("%+030.2f|%-28.20f|%#.0f", 1e20, 0x1p-20, 1e18);
        Tests.Expect("0x1.fffffffffffffp+1023", "%.13a", Largest);
        Tests.Expect("1.25000e+00", "%.5e", 1.25);
        Tests.Expect("1e+01|1.00E+03|1E+04|10000.", "%.0g|%#.3G|%.0E|%#.0f", 9.75, 999.75, 9999.75, 9999.75);
        Tests.Compare("%+.0d|%.0u|%05.0d|%+05d", 0, 0u, 0, 0);
        unsigned long long const Boundaries[] = { 10000ULL, 100000000ULL, 1000000000000ULL, 10000000000000000ULL };
        for (unsigned long long const Power : Boundaries)
        {
            Tests.Compare("%llu|%llu|%llu|%+lld|%020llu", Power - 1, Power, Power + 1, -static_cast<long long>(Power), Power + 93);
        }
        Tests.Compare("%.0f|%.0f|%.0f|%.0f", 7654321.0, 87654321.0, 987654321.0, 1234567890123456.0);
        Tests.Compare("%.0f|%.0f|%.0f|%.0f", 100123456.0, 100001234.0, 100000001.0, 10000000000000002.0);
        Tests.Expect("1.0000000000000002e+16", "%.16e", 10000000000000002.0);
        Tests.Compare("%.7e|%.8e|%.9e|%.16e", 1.0078125, 1.00390625, 1.001953125, 1.0000152587890625);
        Tests.Compare("%.7f|%.8f|%.9f|%.16f", 1.0078125, 1.00390625, 1.001953125, 1.0000152587890625);
        Tests.Expect("12,345,678.00390625", "%'.8f", 12345678.00390625);
        Tests.Expect("1,234.125|12,345.125|123,456.125", "%'.3f|%'.3f|%'.3f", 1234.125, 12345.125, 123456.125);
        Tests.Expect("0.|-0.00|0.0001|0.000000e+00", "%#.0f|%.2f|%.4g|%e", 0.0, -0.001, 0.0001, 0.0);
        Tests.Expect("0x1p+9|0X1P-10|0x1p+100|0X1P-1000", "%.0a|%.0A|%.0a|%.0A", 0x1p9, 0x1p-10, 0x1p100, 0x1p-1000);
        Tests.Expect("18,446,744,073,709,551,615|10,000,000,000,000,001", "%'llu|%'llu",
                     18446744073709551615ULL, 10000000000000001ULL);
        stbsp_set_separators('_', ',');
        Tests.Expect("1_000_000,00 10_000_000,00 100_000_000,00", "%'.2f %'.2f %'.2f", 1e6, 1e7, 1e8);
        for (int Offset = 0; Offset < 8; ++Offset)
        {
            const std::string Prefix(Offset, 'x');
            Tests.Expect(Prefix + "1_000_000_000_000_000_000,00|0,000000000000125!", "%s%'.2f|%'.15f!",
                         Prefix.c_str(), 1e18, 1.25e-13);
            Tests.Expect(Prefix + "10_000_000_000_000_000_000|100_000_000_000_000_000_000", "%s%'.0f|%'.0f",
                         Prefix.c_str(), 1e19, 1e20);
        }
        stbsp_set_separators(',', '.');
        Tests.Expect("11111111,11111111,11111111,11111111,11111111,11111111,11111111,11111111",
                     "%'llb", std::numeric_limits<unsigned long long>::max());
        Tests.Expect("0", "%'u", 0u);
    }
    if (Tests.WantsIssue(10))
    {
        Tests.Expect("001", "%#.3o", 1u);
        Tests.Expect("0", "%#.0o", 0u);
        Tests.Expect("   0|    |    |    ", "%#04.0o|%#04.0x|%#04.0X|%#04.0b", 0u, 0u, 0u, 0u);
        Tests.Expect("0X1234,5678,9ABC,DEF0|01,234,567|0B1,00000001", "%#'llX|%#'o|%#'B",
                     0x123456789abcdef0ULL, 01234567u, 0x101u);
        for (unsigned Shift = 0; Shift < 64; Shift += 4)
        {
            unsigned long long const Value = 0xabcdef0123456789ULL >> Shift;
            Tests.Compare("%#llx|%016llX|%llo", Value, Value, Value);
        }
        Tests.Expect("0|0|0|", "%llx|%#llX|%#.0llo|%.0llx", 0ULL, 0ULL, 0ULL, 0ULL);
        Tests.Expect("10000000,00000000,00000000,00000000,00000000,00000000,00000000,00000001",
                     "%'llb", 0x8000000000000001ULL);
        Tests.Expect("(nullptr)|0x1a2b3c4d", "%#p|%#p", static_cast<void *>(nullptr), reinterpret_cast<void *>(uintptr_t(0x1a2b3c4d)));
    }
    if (Tests.WantsIssue(14))
    {
        Tests.Expect("0x1.0091177587f83p-1022", "%a", 2.23e-308);
        Tests.Expect("0x0.0000000000001p-1022", "%a", 0x1p-1074);
        Tests.Expect("0x0p+0|-0X0P+0|0x1.p+0|0X1.8P+0  ", "%a|%A|%#a|%-10A", 0.0, -0.0, 1.0, 1.5);
        Tests.Expect("0x0.02p-1022|0x1.123456789abp-32|0x1.800000p+0", "%a|%a|%.6a",
                     0x1p-1029, 0x1.123456789abp-32, 1.5);
        Tests.Expect("-0x1.123456789abcdp-83", "%a", -0x1.123456789abcdp-83);
        Tests.Expect("0X1.A0B0C0D0E0F0100P+0", "%.15A", 0x1.a0b0c0d0e0f01p0);
        Tests.Expect("0x1.p+0|0x1.1p+99|0x1.0000000000001p-999", "%#.0a|%.1a|%.13a",
                     1.0, 0x1.0fp+99, 0x1.0000000000001p-999);
        // Both neighbors are equally close at a tie, so check the exact digits.
        Tests.Expect("0x1.0p+0|0x1.2p+0|-0X1.AP-7", "%.1a|%.1a|%.1A", 0x1.08p+0, 0x1.18p+0, -0x1.a8p-7);
        Tests.Expect("0x1.2p+0|0x1.3p+0", "%.1a|%.1a", 0x1.27fffffffffffp+0, 0x1.2800000000001p+0);
        Tests.Expect("0x0p-1022|0x2p+0", "%.0a|%.0a", 0x1p-1023, 0x1.8p+0);
        Tests.Expect("0x1.000000000000p+0|0x1.000000000002p+0", "%.12a|%.12a",
                     0x1.0000000000008p+0, 0x1.0000000000018p+0);
        Tests.Compare("%.12e|%.9g|%.8f", 1.23456789e-250, 1.23456789e250, 123.125);
    }
    if (Tests.WantsIssue(15))
    {
        Tests.Expect("+0001", "%0+5d", 1);
        Tests.Expect("0x0000ff", "%0#8x", 255u);
        Tests.Expect("1    :2", "%0-5d:%d", 1, 2);
    }
    if (Tests.WantsIssue(16))
    {
        Tests.Expect("+1", "%+ d", 1);
        Tests.Expect("+1.000000", "% +f", 1.0);
    }
    if (Tests.WantsIssue(17) || Tests.WantsIssue(20))
    {
        Tests.Expect("1         ", "%+-10u", 1u);
        Tests.Expect("0000000001", "% 010u", 1u);
    }
    if (Tests.WantsIssue(18))
    {
        Tests.Expect(std::string(512, '0') + "1", "%0.513x", 1u);
        Tests.Expect(std::string(599, '0') + "1", "%.600b", 1u);
        Tests.Compare("%.600d", 1);
        Tests.Compare("%.600o", 9u);
        Tests.Expect("  01", "%04.2d", 1);
        Tests.Expect("+", "%+.0d", 0);
    }
    if (Tests.WantsIssue(19))
    {
        Tests.Expect("1.23400", "%#g", 1.234);
        Tests.Expect("1.00000e-09", "%#g", 1e-9);
        Tests.Expect("1.", "%#.0f", 1.0);
        Tests.Expect("0.", "%#.0F", 0.125);
        Tests.Expect("+000001.", "%#+08.0f", 1.0);
        Tests.Expect("1.e+00", "%#.0e", 1.0);
        Tests.Expect("0x1.p+0", "%#.0a", 1.0);
        Tests.Expect("0X0.P+0", "%#.0A", 0.0);
        Tests.Expect("1.", "%#.1g", 1.0);
        Tests.Expect("1.E-09", "%#.1G", 1e-9);
        Tests.Expect("1 1e+00 0x1p+0", "%.0f %.0e %.0a", 1.0, 1.0, 1.0);
        Tests.Expect("1 bytes", "%#$$$dbytes", 1);
        Tests.Expect("inf NAN", "%#.0f %#.0A", Infinity, Nan);
        stbsp_set_separators(' ', ',');
        Tests.Expect("1 000, 1,E+00", "%#'.0f %#.0E", 1000.0, 1.0);
        stbsp_set_separators(',', '.');
        Tests.Expect("nan", "%.1g", Nan);
        Tests.Expect("inf", "%.2g", Infinity);
    }
    if (Tests.WantsIssue(7) || Tests.WantsIssue(21) || Tests.WantsIssue(37))
    {
        using SignedSize = std::make_signed<size_t>::type;
        Tests.Expect("4294967313 2 -3", "%ji %zi %ti", intmax_t(4294967313LL), SignedSize(2), ptrdiff_t(-3));
        Tests.Compare("%zu %td", size_t(1234), ptrdiff_t(-56));
    }
    if (Tests.WantsIssue(22))
    {
        const char Format[] = "%s/%s";
        Tests.Expect("%s/%s/%s/%s", Format, Format, Format);
    }
    if (Tests.WantsIssue(23) || Tests.WantsIssue(39))
    {
        Tests.Compare("%.*s", -10, "not truncated");
        Tests.Compare("%.*d", -10, 123);
        Tests.Compare("%.*f %.*e %.*g", -2, 5.0, -9, 5.0, -17, 5.0);
        Tests.Expect("0x1p+0", "%.*a", -3, 1.0);
        Tests.Expect("10.0 k", "%$.*i", -1, 10000);
    }
    if (Tests.WantsIssue(24))
    {
        Tests.Expect("abc   ", "%*s", -6, "abc");
        Tests.Expect("5    ", "%*i", -5, 5);
        // Stop after the first chunk instead of emitting two gigabytes of padding.
        int const Spaces = STB_SPRINTF_MIN > 2 ? STB_SPRINTF_MIN - 1 : 0;
        Tests.ExpectFirstChunk("x" + std::string(Spaces, ' '), "%*s", std::numeric_limits<int>::min(), "x");
        Tests.ExpectFirstChunk(std::string(STB_SPRINTF_MIN, ' '), "%2147483648d", 1);
        Tests.ExpectFirstChunk(std::string(STB_SPRINTF_MIN, '0'), "%.4294967297d", 1);
        Tests.Expect("abc!", "%.18446744073709551617s!", "abc");
    }
    if (Tests.WantsIssue(25))
    {
        Tests.ExpectFirstChunk("x", "x");
        for (int Pad = 0; Pad < 24; ++Pad)
        {
            Tests.Compare(":%*s|%-*d|%0*d|%.*x|%.*f!", Pad + 1, "a", Pad + 2, -7,
                          Pad + 2, -1, Pad + 1, 1u, Pad + 2, 1.25);
            // Shift the padded hex prefix, unpadded sign and exponent across callback boundaries.
            Tests.Compare("%.*s:%#0*x|%+.2e", Pad, "abcdefghijklmnopqrstuvwx", Pad + 3, 1u, 1.25);
        }
#if STB_SPRINTF_MIN >= 3
        // A stopped callback must not reach the following %n, even midway through a field.
        std::string const TwoLeft(STB_SPRINTF_MIN - 2, 'x');
        std::string const ThreeLeft(STB_SPRINTF_MIN - 3, 'x');
        int After = -1;
        Tests.ExpectFirstChunk(TwoLeft + "a", "%s%s%n", TwoLeft.c_str(), "a", &After);
        Tests.ExpectFirstChunk(TwoLeft + "+", "%s%+d%n", TwoLeft.c_str(), 7, &After);
        Tests.ExpectFirstChunk(TwoLeft + "0x", "%s%#x%n", TwoLeft.c_str(), 42u, &After);
        Tests.ExpectFirstChunk(TwoLeft + "0,", "%s%'09d%n", TwoLeft.c_str(), 1, &After);
        Tests.ExpectFirstChunk(TwoLeft + "  ", "%s%4s%n", TwoLeft.c_str(), "z", &After);
        Tests.ExpectFirstChunk(ThreeLeft + "z  ", "%s%-4s%n", ThreeLeft.c_str(), "z", &After);
        Tests.ExpectFirstChunk(ThreeLeft + "1e+", "%s%.0e%n", ThreeLeft.c_str(), 1.0, &After);
        Tests.Require(After == -1, "early stop before %n");
        Tests.ExpectFirstChunk(ThreeLeft + "ab", "%s%s%n%c", ThreeLeft.c_str(), "a", &After, 'b');
        Tests.Require(After == STB_SPRINTF_MIN - 2, "span fits before %n");
#endif
        Tests.Expect("01:02:03/0x00002a|+007|007", "%02u:%02u:%02u/%0#08x|%0+04d|%00*d", 1u, 2u, 3u, 42u, 7, 3, 7);
        Tests.Compare("%c%1c%-1c%3c%-3c%%", 0, 'A', 'B', 0, 'C');
        Tests.Expect("+7|+7|-7|7|+0.|-0.", "% +d|%+ d|% +d|%+ u|%+ #.0f|% +#.0f", 7, 7, -7, 7u, 0.0, -0.0);
        Tests.Expect("2.0 k|2.0 Ki|2.0 K|2.0K", "%$d|%$$d|%$$$d|%$_$$$d", 2000, 2048, 2048, 2048);
        Tests.Expect("999 |1.0 k|1.00 k|-1.02 k|1.02k", "%$d|%$d|%$.2d|%$.2i|%$_.2u", 999, 1000, 1000, -1023, 1023u);
        Tests.Expect("1023 |1.00 Ki|1.0 K", "%$$.2d|%$$.2d|%$$$d", 1023, 1024, 1024);
        Tests.Expect("4.3 G|9223372.0 T|18446744.1 T|-9223372.0 T", "%$u|%$llu|%$llu|%$lld",
                     ~0u, 1ULL << 63, ~0ULL, std::numeric_limits<long long>::min());
        // A value that rounds up to a whole unit takes the next suffix. There is none above T.
        Tests.Expect("1.0 M|999.9 k|1.0 Mi|1000.0 T", "%$d|%$d|%$$d|%$lld", 999999, 999949, 1048575, 999999999999999LL);
        Tests.Expect("1.0 k|-1.0 k|1 k|999 |999.94 |1.000000 k", "%$.1f|%$.1f|%$.0f|%$.0f|%$.2f|%$f",
                     999.96, -999.96, 999.5, 999.4, 999.94, 999.9999996);
        Tests.Expect("000ab|    x|a,b", "%'05s|%'5c|%'s", "ab", 'x', "a,b");
        // The L length reads a double.
        Tests.Expect("1.500000|42|2.5|0X1.8P+0", "%Lf|%d|%Lg|%LA", 1.5, 42, 2.5, 1.5);
        Tests.Expect("-1.5k|2.0 Ki|1T", "%$_.1f|%$$.1F|%$$$_.0f", -1500.0, 2048.0, 0x1p40);
        Tests.Expect("001.5k|+00001.5 k", "%$0_6.1f|%0+$10.1f", 1500.0, 1500.0);
        // Only %f and the decimal integers take a metric suffix.
        Tests.Expect("1250|1E+07|1.25e+03", "%$g|%$G|%$.2e", 1250.0, 1e7, 1250.0);
        Tests.Expect("inf|-INF|nan|NAN", "%$f|%$$F|%$g|%$$A", Infinity, -Infinity, Nan, Nan);
        Tests.Expect(std::string(15, ' ') + "1,234,567", "%'24d", 1234567);
        Tests.Expect("-1,234,567" + std::string(14, ' '), "%-'24d", -1234567);
        Tests.Expect(std::string(16, ' ') + "0000,001", "%'24.8d", 1);
        Tests.Expect("000,001", "%'07i", 1);
        Tests.Expect("0000,001", "%'08i", 1);
        Tests.Expect("0,000,001", "%'09i", 1);
        Tests.Expect("-0000,001", "%'09i", -1);
        Tests.Expect("0000,001", "%'.8d", 1);
        Tests.Expect("0x00000,0001", "%#'012x", 1u);
        Tests.Expect("0000,001.00", "%'011.2f", 1.0);
        Tests.Expect(std::string(17, 'x') + "0000,001", "%s%'08d", "xxxxxxxxxxxxxxxxx", 1);
        stbsp_set_separators('_', '.');
        Tests.Expect("0000_001", "%'08i", 1);
        // Four through eight padding bytes, including a separator in the second half of a word.
        Tests.Expect("0_001|00_001|000_001|0_000_012|00_000_012", "%'05d|%'06d|%'07d|%'09d|%'010d", 1, 1, 1, 12, 12);
        for (int Width = 32; Width < 40; ++Width)
        {
            std::string Padded(Width, '0');
            Padded[Width - 1] = '1';
            for (int Pos = Width - 4; Pos > 0; Pos -= 4)
            {
                Padded[Pos] = '_';
            }
            Tests.Expect(Padded, "%'0*d", Width, 1);
            Tests.Expect(Padded, "%'.*o", Width, 1u);
            Tests.Expect("-" + Padded, "%'0*.0f", Width + 1, -1.0);
            const std::string Spaces(Width - 1, ' ');
            Tests.Expect(Spaces + "x|" + Padded + "|x" + Spaces, "%*s|%'0*d|%-*s", Width, "x", Width, 1, Width, "x");
        }
        stbsp_set_separators(',', '.');
    }
    if (Tests.WantsIssue(26))
    {
        Tests.Expect("-0X1.AB0P-5", "%.3A", -0x1.abp-5);
    }
    if (Tests.WantsIssue(27))
    {
        Tests.Expect("inf:3", "%a:%d", Infinity, 3);
        Tests.Expect("NAN", "%A", Nan);
    }
    if (Tests.WantsIssue(28))
    {
        Tests.Expect("   inf", "%06f", Infinity);
    }
    if (Tests.WantsIssue(29))
    {
        Tests.Expect("inf INF nan", "%g %G %f", Infinity, Infinity, Nan);
        Tests.Expect("1.000000", "%F", 1.0);
    }
    if (Tests.WantsIssue(31))
    {
        signed char Bytes[] = { -1, 11, 12, 13 };
        short Shorts[] = { -1, 14 };
        int Count = -1;
        long LongCount = -1;
        long long WideCount = -1;
        intmax_t MaxCount = -1;
        std::make_signed<size_t>::type SizeCount = -1;
        ptrdiff_t DiffCount = -1;
        Tests.Expect(std::string(20, ' ') + "x///////!", "%21s%hhn/%hn/%n/%ln/%lln/%jn/%zn/%tn!", "x",
                     Bytes, Shorts, &Count, &LongCount, &WideCount, &MaxCount, &SizeCount, &DiffCount);
        Tests.Require(Bytes[0] == 21 && Bytes[1] == 11 && Bytes[2] == 12 && Bytes[3] == 13, "%hhn extent");
        Tests.Require(Shorts[0] == 22 && Shorts[1] == 14, "%hn extent");
        Tests.Require(Count == 23 && LongCount == 24 && WideCount == 25, "%n, %ln, %lln");
        Tests.Require(MaxCount == 26 && SizeCount == 27 && DiffCount == 28, "%jn, %zn, %tn");
        Tests.Expect("abc", "a%I32nb%I64nc%In", &Count, &WideCount, &DiffCount);
        Tests.Require(Count == 1 && WideCount == 2 && DiffCount == 3, "Microsoft count lengths");
        char Text[4];
        const char *Format = "%600s%hn!";
        const int Length = stbsp_snprintf(Text, sizeof(Text), Format, "end", Shorts);
        Tests.Require(Length == 601 && Shorts[0] == 600 && Shorts[1] == 14, "%hn after truncation");
    }
    if (Tests.WantsIssue(32))
    {
        Tests.Expect("23", "%hhx", 0x123);
        Tests.Expect("1", "%hhu", 257);
        Tests.Expect("-128 127 255", "%hhd %hhi %hhu", 128, -129, -1);
        Tests.Expect("-32768 32767 65535", "%hd %hi %hu", 32768, -32769, -1);
        Tests.Expect("0x23 0X2345 777", "%#hhx %#hX %ho", 0x123, 0x12345, 0x101ff);
        Tests.Expect("0b101 0B11", "%#hhb %#hB", 0x105, 0x10003);
        Tests.Expect("-001::42", "%04hhd:%.0hu:%d", 255, 65536, 42);
        Tests.Expect("a", "%c", 0x161);
    }
    if (Tests.WantsIssue(33))
    {
        alignas(4) const char Format[] = "%s %d %d";
        alignas(8) const char Literal[] = "0123456789abcdef01234567";
        Tests.Expect("123 1 2", Format, "123", 1, 2);
        Tests.Expect(Literal, Literal);
        Tests.Expect(Literal + 1, Literal + 1);
        Tests.Expect("abcd%efgh", "abcd%%efgh");
        alignas(8) char const HighBytes[] = "\245\200\377\001$\244!%%\201.";
        Tests.Expect("\245\200\377\001$\244!%\201.", HighBytes);
#if STB_SPRINTF_MIN >= 8
        // The '%' is the last byte in the aligned word. Its field can fill the chunk.
        alignas(16) char const AtEnd[] = "xxxxxx%sabcdefg%d";
        std::string const Fill(STB_SPRINTF_MIN - 8, 'x');
        Tests.ExpectFirstChunk(Fill + "abcdefg1", AtEnd + 6, Fill.c_str(), 12);
#endif

        alignas(16) char Pattern[48];
        for (int End = 8; End < 32; ++End)
        {
            std::memset(Pattern, 'a', sizeof(Pattern));
            std::memcpy(Pattern + End, "%s%%end", sizeof("%s%%end"));
            for (int Start = 0; Start < 16 && Start < End; ++Start)
            {
                Tests.Expect(std::string(End - Start, 'a') + "42%end", Pattern + Start, "42");
                Tests.Expect(std::string(Pattern + Start), "%s", Pattern + Start);
            }
            Pattern[End] = '\0';
            Tests.Expect(std::string(End, 'a'), Pattern);
        }

        // A precision can end on either byte of a pair, with no terminator in the field.
        alignas(16) char Field[32];
        std::memset(Field, 0xff, sizeof(Field));
        for (int Limit = 0; Limit <= 32; ++Limit)
        {
            Tests.Expect(std::string(Field, Limit), "%.*s", Limit, Field);
        }
        for (int End = 0; End < 16; ++End)
        {
            Field[End] = '\0';
            Field[End + 1] = '%';
            Tests.Expect(std::string(Field, End), "%.*s", 32, Field);
            Tests.Expect(std::string(Field, End), Field);
            Field[End] = static_cast<char>(0xff);
        }
#if !defined(STB_SPRINTF_NOUNALIGNED) && STB_SPRINTF_MIN >= 4
        // The literal is word-aligned and the callback has exactly four bytes left.
        alignas(8) const char Boundary[] = "xxxxxx%sABCDEFGH";
        const std::string Prefix(STB_SPRINTF_MIN - 4, 'x');
#if (defined(__SANITIZE_ADDRESS__) && __SANITIZE_ADDRESS__) || defined(__SANITIZE_HWADDRESS__)
        constexpr bool bByteScan = true;
#elif defined(__has_feature)
        constexpr bool bByteScan = __has_feature(address_sanitizer) || __has_feature(hwaddress_sanitizer) ||
                                   __has_feature(memory_sanitizer);
#else
        constexpr bool bByteScan = false;
#endif
        Tests.ExpectFirstChunk(Prefix + (bByteScan ? "ABC" : "ABCD"), Boundary + 6, Prefix.c_str());
#if STB_SPRINTF_MIN >= 12
        // Four bytes followed by an aligned eight can fill the chunk before '%%'.
        alignas(16) char const Pair[] = "xx%sabcdefghijkl%%";
        std::string const BeforePair(STB_SPRINTF_MIN - 12, 'x');
        Tests.ExpectFirstChunk(BeforePair + (bByteScan ? "abcdefghijk" : "abcdefghijkl"), Pair + 2, BeforePair.c_str());
#endif
#endif
    }
    if (Tests.WantsIssue(34))
    {
        static_assert(sizeof(stbsp__uintptr) >= sizeof(void *), "Pointer values must not be truncated");
        TestPointer(Tests, 0);
        TestPointer(Tests, std::numeric_limits<uintptr_t>::max());
        TestPointer(Tests, reinterpret_cast<uintptr_t>(&Tests));
    }
    if (Tests.WantsIssue(35) || Tests.WantsIssue(41))
    {
        int (*const Print)(char *, size_t, const char *, ...) = stbsp_snprintf;
        char Text[64];
        const size_t Wide = static_cast<size_t>(std::numeric_limits<int>::max()) + 1;
        for (size_t Limit : { Wide, std::numeric_limits<size_t>::max() })
        {
            std::memset(Text, Guard, sizeof(Text));
            const int Length = Print(Text, Limit, "%32s!", "end");
            Tests.Require(Length == 33 && std::memcmp(Text + 29, "end!", 5) == 0 && Text[34] == Guard,
                          "capacity beyond INT_MAX with a short result");
            Tests.Require(PrintToLimit(Text, Limit, "%d", 42) == 2 && std::memcmp(Text, "42", 3) == 0,
                          "vsnprintf with capacity beyond INT_MAX");
        }
        Tests.Require(Print(nullptr, 0, "%50d", 1) == 50, "zero count with null destination");
        Text[0] = Guard;
        Tests.Require(Print(Text, 0, "x") == 1 && Text[0] == Guard, "zero count with destination");

        constexpr char Alphabet[] = "abcdefghijklmnopqrstuvwxyz0123456789";
        for (size_t Kept = 0; Kept < sizeof(Alphabet) - 1; ++Kept)
        {
            std::memset(Text, Guard, sizeof(Text));
            const int Length = Print(Text + 1, Kept + 1, "%s", Alphabet);
            Tests.Require(Length == static_cast<int>(sizeof(Alphabet) - 1) && Text[0] == Guard &&
                          std::memcmp(Text + 1, Alphabet, Kept) == 0 && Text[Kept + 1] == '\0' &&
                          Text[Kept + 2] == Guard, "snprintf partial chunk extent");
        }

#if STB_SPRINTF_MIN >= 2
        char Direct[2 * STB_SPRINTF_MIN] = {};
        stbsp__context Context = {};
        Context.buf = Direct;
        Context.remaining = sizeof(Direct) - 1;
        char *const Last = stbsp__clamp_callback(Direct, &Context, STB_SPRINTF_MIN);
        Tests.Require(Last == Direct + STB_SPRINTF_MIN, "snprintf writes the last full chunk directly");
        char *const Next = stbsp__clamp_callback(Last, &Context, STB_SPRINTF_MIN);
        Tests.Require(Next == Context.tmp && Context.buf == Direct + sizeof(Direct) - 1 && Context.remaining == 0,
                      "snprintf stops advancing at the terminator");
#endif

        Tests.Expect("", "");
        std::string const Prefix(std::max(0, STB_SPRINTF_MIN - 3), 'x');
        Tests.Expect(Prefix + "ab", "%sab", Prefix.c_str());
        Tests.Expect(Prefix + "abc", "%sabc", Prefix.c_str());
        const std::string Message(std::min(2 * STB_SPRINTF_MIN, 1024), 'x');
        Tests.Expect(Message, "%s", Message.c_str());
    }
    if (Tests.WantsIssue(40))
    {
        alignas(4) const char Source[] = "xxxhello";
        alignas(4) const char Format[] = "xxx%s/%s";
        alignas(8) const char Words[] = "0123456789abcdef0123456789abcdef";
        const std::string Blocks = std::string(Words) + Words + "tail-end";
        Tests.Expect("hello/world", Format + 3, Source + 3, "world");
        Tests.Expect("abcdefghijklmnopqrstuvwxyz0123456789", "%s%s%s%s%s%s%s%s",
                     "abcd", "e", "fghijkl", "mn", "opqrst", "uvw", "xyz01", "23456789");
        for (int Value : { 1, 12, 123, 1234, 12345, 123456, 1234567, 12345678 })
        {
            Tests.Compare("%d", Value);
            Tests.Compare("%d/%+d", -Value, Value);
        }
        for (int Room = 2; Room <= 33 && Room <= STB_SPRINTF_MIN; ++Room)
        {
            std::string const Prefix(STB_SPRINTF_MIN - Room, 'x');
            Tests.ExpectFirstChunk(Prefix + Blocks.substr(0, Room), "%s%s", Prefix.c_str(), Blocks.c_str());
            if (Room <= 8)
            {
                Tests.ExpectFirstChunk(Prefix + std::string("12345678", Room), "%s%d", Prefix.c_str(), 12345678);
            }
        }
        // Every bounded read ends exactly at the end of the unterminated source.
        alignas(16) char Field[65];
        std::memcpy(Field, Blocks.data(), sizeof(Field));
        for (int Length = 1; Length <= static_cast<int>(sizeof(Field)); ++Length)
        {
            Tests.Compare("[%.*s]", Length, Field + sizeof(Field) - Length);
        }
        for (int Offset = 0; Offset < 8; ++Offset)
        {
            Tests.Compare(":%.*s!", 64 + Offset, Blocks.c_str());
            for (int Length = 0; Length < 24; ++Length)
            {
                Tests.Compare("%.*s%.*s!", Offset, Words, Length, Words + 7 - Offset);
            }
        }
        for (int Offset = 0; Offset < 4; ++Offset)
        {
            Tests.Compare("prefix:%s/%s:tail", Source + Offset, Source + 3 - Offset);
            Tests.Compare("%sABCDEFGH%s", Words + Offset, Words + 3 - Offset);
        }
    }
    if (Tests.WantsIssue(42))
    {
        alignas(4) char Scratch[66];
        for (int Offset = 1; Offset <= 4; ++Offset)
        {
            std::memset(Scratch, Guard, sizeof(Scratch));
            char *const Out = Scratch + Offset;
            for (unsigned Pair = 0; Pair < 100; ++Pair)
            {
                stbsp__write_digit_pair(Out, Pair);
                Tests.Require(Out[-1] == Guard && Out[0] == '0' + static_cast<int>(Pair / 10) &&
                              Out[1] == '0' + static_cast<int>(Pair % 10) && Out[2] == Guard, "digit pair extent");
            }
        }
        const char *Digits = nullptr;
        unsigned Length = 0;
        int Decimal = 0;
        stbsp__real_to_str(&Digits, &Length, Scratch + 1, &Decimal, 525.25, 2);
        Tests.Require(Length == 5 && Decimal == 3 && std::memcmp(Digits, "52525", 5) == 0 &&
                      Scratch[0] == Guard && Scratch[65] == Guard, "odd decimal scratch");
        Tests.Compare("%u|%.4f", 100000001u, 100000001.0625);
        Tests.Compare("x%025llu|%-29.10f|%20d", 18446744073709551615ULL, 0.125, -12);
    }
    if (Tests.WantsIssue(46))
    {
        Tests.Expect("abc", "abc%\0more");
        Tests.Expect("abc", "abc%05");
        Tests.Expect("abc", "abc%ll");
    }
    // nothings/stb#1725: -fsanitize=signed-integer-overflow catches overflow even when the digits match.
    if (Tests.WantsIssue(1725))
    {
        constexpr int MinInt = std::numeric_limits<int>::min();
        constexpr long long MinLongLong = std::numeric_limits<long long>::min();
        Tests.Expect("-2147483648", "%d", MinInt);
        Tests.Expect("-9223372036854775808", "%lld", MinLongLong);
        Tests.Expect("-2,147,483,648|-9,223,372,036,854,775,808", "%'i|%'lli", MinInt, MinLongLong);
        Tests.Compare("%i|%lli", MinInt + 1, MinLongLong + 1);
    }
}

// The decimal converter promises round trips, not digit-for-digit equality
// to arbitrarily high precision. Compare the parsed results in the input type.
using Counter = unsigned long long;
struct Statistics
{
    Counter Count = 0;
    Counter Different = 0;
    Counter StbCloser = 0;
    Counter LibcCloser = 0;
    Counter MaxGap = 0;
    Counter Invalid = 0;
    std::string Example;

    void Merge(const Statistics &Other)
    {
        Count += Other.Count;
        Different += Other.Different;
        StbCloser += Other.StbCloser;
        LibcCloser += Other.LibcCloser;
        Invalid += Other.Invalid;
        MaxGap = std::max(MaxGap, Other.MaxGap);
        if (Example.empty())
        {
            Example = Other.Example;
        }
    }
};

template <class Real>
bool TryParse(const char *Text, Real &OutValue)
{
    char *End;
    OutValue = static_cast<Real>(std::strtod(Text, &End));
    if (End == Text)
    {
        return false;
    }
    while (*End == ' ')
    {
        ++End;
    }
    return *End == '\0' && !std::isnan(OutValue);
}

template <class Real, class... Fields>
void CheckNumber(Statistics &Stats, Real Value, const char *Format, Fields... Options)
{
    char Reference[1024];
    char Actual[1024];
    const int A = std::snprintf(Reference, sizeof(Reference), Format, Options..., static_cast<double>(Value));
    const int B = stbsp_sprintf(Actual, Format, Options..., static_cast<double>(Value));
    ++Stats.Count;
    if (A < 0 || A >= static_cast<int>(sizeof(Reference)) || B < 0 || B >= static_cast<int>(sizeof(Actual)) ||
        Actual[B] != '\0' || std::strlen(Actual) != static_cast<size_t>(B))
    {
        ++Stats.Invalid;
        if (Stats.Example.empty())
        {
            Stats.Example = std::string(Format) + ": invalid length or terminator";
        }
        return;
    }
    if (A == B && std::memcmp(Actual, Reference, B) == 0)
    {
        return;
    }
    Real LibcValue;
    Real StbValue;
    if (!TryParse(Reference, LibcValue) || !TryParse(Actual, StbValue) ||
        std::signbit(LibcValue) != std::signbit(StbValue))
    {
        ++Stats.Invalid;
    }
    else
    {
        using Bits = typename std::conditional<sizeof(Real) == 4, uint32_t, uint64_t>::type;
        const Counter Left = CopyBits<Bits>(LibcValue);
        const Counter Right = CopyBits<Bits>(StbValue);
        if (Left == Right)
        {
            return;
        }
        ++Stats.Different;
        Stats.MaxGap = std::max(Stats.MaxGap, Left > Right ? Left - Right : Right - Left);
        const double First = std::fabs(static_cast<double>(LibcValue) - Value);
        const double Second = std::fabs(static_cast<double>(StbValue) - Value);
        if (First == Second)
        {
            return;
        }
        if (Second < First)
        {
            ++Stats.StbCloser;
            return;
        }
        ++Stats.LibcCloser;
    }
    if (Stats.Example.empty())
    {
        char Description[2304];
        std::snprintf(Description, sizeof(Description), "%.17g [%s]: libc '%s', stb '%s'",
                      static_cast<double>(Value), Format, Reference, Actual);
        Stats.Example = Description;
    }
}

constexpr uint64_t Mantissas[] =
{
    0, (1ULL << 52) - 1, 1ULL << 51, 1ULL << 25, (1ULL << 24) - 1, 2, 1
};

void CheckFloatExponent(Statistics &Stats, int Exponent, bool bFull)
{
    const uint32_t Step = bFull ? 29 : 0x1fffff;
    for (uint32_t Sign = 0; Sign < 2; ++Sign)
    {
        const uint32_t Head = (Sign << 31) | (static_cast<uint32_t>(Exponent) << 23);
        for (uint32_t Mantissa = 0; Mantissa < (1u << 23); Mantissa += Step)
        {
            const float Value = CopyBits<float>(Head | Mantissa);
            CheckNumber(Stats, Value, "%.50f");
            CheckNumber(Stats, Value, "%1.8e");
            CheckNumber(Stats, Value, "%1.8g");
            if (std::fabs(Value) < 10000000.0f)
            {
                CheckNumber(Stats, Value, "%1.8f");
            }
        }
    }
}

void CheckDoubleFormats(Statistics &Stats, double Value, bool bPattern)
{
    for (const char *Format : { "%.18g", "%.340f", "%.330f", "%.32f", "%64.32f", "%064.32f", "%-064.32f",
                                "% 064.32f", "%+064.32f", "%8.32f", "%+8.32f", "%.32e", "%64.32e", "%064.32e",
                                "%-064.32e", "% 064.32e", "%+064.32e", "%8.32e", "%+8.32e" })
    {
        CheckNumber(Stats, Value, Format);
    }
    CheckNumber(Stats, Value, bPattern ? "%.17e" : "%.330e");
    if (bPattern)
    {
        for (const char *Format : { "%64.32g", "%064.32g", "%-064.32g", "% 064.32g", "%+064.32g", "%68.32g", "%+68.32g" })
        {
            CheckNumber(Stats, Value, Format);
        }
    }
}

void CheckDoubleExponent(Statistics &Stats, int Exponent, bool bFull)
{
    for (uint64_t Sign = 0; Sign < 2; ++Sign)
    {
        const uint64_t Head = (Sign << 63) | (static_cast<uint64_t>(Exponent) << 52);
        for (uint64_t Bits : Mantissas)
        {
            CheckDoubleFormats(Stats, CopyBits<double>(Head | Bits), false);
        }
        for (uint64_t Pattern = 0; Pattern < 2048; Pattern += bFull ? 1 : 1023)
        {
            const uint64_t Bits = Head | (Pattern << 41) | (Pattern << 30) | (Pattern << 19) | (Pattern << 8);
            CheckDoubleFormats(Stats, CopyBits<double>(Bits), true);
            CheckDoubleFormats(Stats, CopyBits<double>(Bits | 255), true);
        }
    }
}

void CheckHexExponent(Statistics &Stats, int Exponent, bool)
{
    for (uint64_t Sign = 0; Sign < 2; ++Sign)
    {
        const uint64_t Head = (Sign << 63) | (static_cast<uint64_t>(Exponent) << 52);
        for (uint64_t Bits : Mantissas)
        {
            const double Value = CopyBits<double>(Head | Bits);
            for (const char *Format : { "%.32a", "%64.32a", "%064.32a", "%-064.32a", "% 064.32a", "%+064.32a",
                                        "%8.32a", "%+8.32a" })
            {
                CheckNumber(Stats, Value, Format);
            }
            for (int Precision = 0; Precision <= 20; ++Precision)
            {
                CheckNumber(Stats, Value, "%.*a", Precision);
            }
        }
    }
}

void CheckPower(Statistics &Stats, int Power, bool bFull)
{
    // The end jobs cover zero, the least subnormal, and the upper end of binary64.
    double Edge = 0.0;
    if (Power == -324)
    {
        Edge = std::numeric_limits<double>::denorm_min();
    }
    else if (Power == 309)
    {
        Edge = 1.79769e308;
    }
    else if (Power > -324)
    {
        char Text[32];
        std::snprintf(Text, sizeof(Text), "1e%d", Power);
        Edge = std::strtod(Text, nullptr);
    }
    const uint64_t Center = CopyBits<uint64_t>(Edge);
    const uint64_t Radius = bFull ? 100000 : 1;
    const uint64_t First = Center > Radius ? Center - Radius : 0;
    const uint64_t Count = bFull ? Radius * 2 : 3;
    for (uint64_t Index = 0; Index < Count; ++Index)
    {
        CheckNumber(Stats, CopyBits<double>(First + Index), "%.18g");
    }
}

struct Sweep
{
    const char *Name;
    int First;
    int Last;
    int Unit;
    void (*Check)(Statistics &, int, bool);
};

constexpr Sweep Sweeps[] =
{
    { "float", 1, 254, 127, CheckFloatExponent },
    { "double", 0, 2046, 1023, CheckDoubleExponent },
    { "hex", 0, 2046, 1023, CheckHexExponent },
    { "powers", -325, 309, 0, CheckPower }
};

enum class Coverage
{
    Smoke,
    Vectors,
    Sample,
    Full
};

Statistics RunSweep(const Sweep &Work, Coverage Mode, unsigned Jobs)
{
    const bool bFull = Mode == Coverage::Full;
    std::vector<int> Indices;
    for (int Index = Work.First; Index <= Work.Last; ++Index)
    {
        const bool bSample = Work.Last < 1000 || Index % 128 == 0 || Index == Work.First + 1 || Index == Work.Last;
        if (bFull || Index == Work.Unit || (Mode == Coverage::Sample && bSample))
        {
            Indices.push_back(Index);
        }
    }
    std::atomic<size_t> Next{0};
    std::mutex Lock;
    Statistics Results;
    size_t Completed = 0;
    const auto Worker = [&]()
    {
        for (;;)
        {
            const size_t Job = Next.fetch_add(1);
            if (Job >= Indices.size())
            {
                return;
            }
            Statistics Local;
            Work.Check(Local, Indices[Job], bFull);
            const std::lock_guard<std::mutex> GuardLock(Lock);
            ++Completed;
            Results.Merge(Local);
            if (bFull)
            {
                std::printf("  %s %zu/%zu: exponent %d, %llu samples, %llu errors\n", Work.Name, Completed,
                            Indices.size(), Indices[Job], Local.Count, Local.Invalid + Local.LibcCloser);
            }
        }
    };
    std::vector<std::thread> Threads;
    if (bFull)
    {
        for (unsigned Index = 1; Index < Jobs; ++Index)
        {
            Threads.emplace_back(Worker);
        }
    }
    Worker();
    for (std::thread &Thread : Threads)
    {
        Thread.join();
    }
    std::printf("%-9s %llu comparisons: %llu different, %llu stb closer, %llu libc closer, max %llu ULP, %llu invalid\n",
                Work.Name, Results.Count, Results.Different, Results.StbCloser, Results.LibcCloser, Results.MaxGap, Results.Invalid);
    if (!Results.Example.empty())
    {
        std::printf("  First failure: %s\n", Results.Example.c_str());
    }
    return Results;
}

void PrintUsage()
{
    std::puts("Usage: StbSprintfTest [--smoke | --vectors | --issue N | --full [float|double|hex|powers]] [--jobs N]\n"
              "  --issue   Run just the regressions for one GitHub issue.\n"
              "  Default: formatting cases and sampled numeric comparisons.\n"
              "  --smoke   Check the API and one exponent per numeric path.\n"
              "  --vectors Only the fixed extension, upstream, and third-party examples.\n"
              "  --full    Long sweeps; optional name selects just one sweep. Ctrl+C to stop.\n"
              "  --jobs    Workers for full sweeps (1..64).");
}
} // namespace

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    TestCases Tests;
    Coverage Mode = Coverage::Sample;
    const Sweep *Selected = nullptr;
    unsigned Jobs = std::min(32u, std::max(1u, std::thread::hardware_concurrency()));
    for (int Index = 1; Index < argc; ++Index)
    {
        const std::string Arg(argv[Index]);
        if (Arg == "--smoke" && Mode == Coverage::Sample)
        {
            Mode = Coverage::Smoke;
        }
        else if (Arg == "--vectors" && Mode == Coverage::Sample)
        {
            Mode = Coverage::Vectors;
        }
        else if (Arg == "--issue" && Mode == Coverage::Sample && Index + 1 < argc)
        {
            ++Index;
            char *End;
            const long Number = std::strtol(argv[Index], &End, 10);
            if (*End || Number < 1 || Number > std::numeric_limits<int>::max())
            {
                PrintUsage();
                return 2;
            }
            Tests.SelectedIssue = static_cast<int>(Number);
            Mode = Coverage::Vectors;
        }
        else if (Arg == "--full" && Mode == Coverage::Sample)
        {
            Mode = Coverage::Full;
            if (Index + 1 < argc && argv[Index + 1][0] != '-')
            {
                ++Index;
                for (const Sweep &Work : Sweeps)
                {
                    if (std::strcmp(Work.Name, argv[Index]) == 0)
                    {
                        Selected = &Work;
                    }
                }
                if (!Selected)
                {
                    PrintUsage();
                    return 2;
                }
            }
        }
        else if (Arg == "--jobs" && Index + 1 < argc)
        {
            ++Index;
            char *End;
            const long Value = std::strtol(argv[Index], &End, 10);
            if (*End || Value < 1 || Value > 64)
            {
                PrintUsage();
                return 2;
            }
            Jobs = static_cast<unsigned>(Value);
        }
        else
        {
            PrintUsage();
            return Arg == "--help" ? 0 : 2;
        }
    }

    std::printf("stb_sprintf: %zu-bit, callback buffer %d\n", sizeof(void *) * 8, STB_SPRINTF_MIN);
    if (Mode != Coverage::Vectors)
    {
        Tests.Run("API and buffers", TestBuffers);
    }
    if (Mode == Coverage::Sample || Mode == Coverage::Full)
    {
        Tests.Run("strings", TestStrings);
        Tests.Run("integer and pointer", TestIntegers);
        Tests.Run("rounding", TestRounding);
    }
    if (Tests.SelectedIssue)
    {
        Tests.Run("stb_sprintf issue", TestIssueCases);
        if (!Tests.Count)
        {
            std::printf("No cases for issue #%d\n", Tests.SelectedIssue);
            return 2;
        }
    }
    else if (Mode != Coverage::Smoke)
    {
        Tests.Run("stb extensions", TestExtensions);
        Tests.Run("string slices", TestStringSlices);
        Tests.Run("C23 bit widths", TestBitWidths);
#ifndef STB_SPRINTF_NOWIDE
        Tests.Run("wide text", TestWideText);
#endif
        Tests.Run("float edges", TestFloatEdges);
        Tests.Run("format matrix", TestFormatMatrix);
        Tests.Run("nothings/stb", TestStbExamples);
        Tests.Run("stb_sprintf issues", TestIssueCases);
        Tests.Run("libc-test", TestLibcCases);
        Tests.Run("mpaland/printf", TestPalandCases);
    }
    std::printf("Formatting: %d checks, %d unexpected\n", Tests.Count, Tests.Failed);
    const int FormattingErrors = Tests.Failed;
    if (Mode == Coverage::Vectors)
    {
        return FormattingErrors ? 1 : 0;
    }

    Statistics Numbers;
    CheckNumber(Numbers, 0.3, "%.40f");
    if (!Numbers.Example.empty())
    {
        std::printf("  Decimal round trip: %s\n", Numbers.Example.c_str());
    }
    for (const Sweep &Work : Sweeps)
    {
        if (!Selected || &Work == Selected)
        {
            Numbers.Merge(RunSweep(Work, Mode, Jobs));
        }
    }
    const Counter Errors = Numbers.LibcCloser + Numbers.Invalid + FormattingErrors;
    std::printf("%s: %llu numeric comparisons, %llu failures total\n", Errors ? "FAIL" : "PASS", Numbers.Count, Errors);
    return Errors ? 1 : 0;
}
