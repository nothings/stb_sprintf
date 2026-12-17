#pragma once

/*
Selected test vectors adapted from:
  https://repo.or.cz/libc-test.git/blob/HEAD:/src/functional/snprintf.c
  Copyright (c) 2005-2013 libc-test AUTHORS
  https://github.com/mpaland/printf/tree/master/test
  Copyright (c) 2014 Marco Paland

The MIT License (MIT)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

template <class Suite>
void TestLibcCases(Suite &Tests)
{
    Tests.Expect("0012", "%04d", 12);
    Tests.Expect("012", "%.3d", 12);
    Tests.Expect(" 12", "%3d", 12);
    Tests.Expect("12 ", "%-3d", 12);
    Tests.Expect("+12", "%+3d", 12);
    Tests.Expect("+12  ", "%+-5d", 12);
    Tests.Expect("+12  ", "%+- 5d", 12);
    Tests.Expect(" 12  ", "%- 5d", 12);
    Tests.Expect(" 12", "% d", 12);
    Tests.Expect("12   ", "%0-5d", 12);
    Tests.Expect("12   ", "%-05d", 12);

    Tests.Expect("", "%.0d", 0);
    Tests.Expect("", "%.0o", 0u);
    Tests.Expect("0", "%#.0o", 0u);
    Tests.Expect("", "%#.0x", 0u);
    Tests.Expect("  ", "%2.0u", 0u);
    Tests.Expect("  ", "%02.0u", 0u);
    Tests.Expect("  ", "%2.0d", 0);
    Tests.Expect("  ", "%02.0d", 0);
    Tests.Expect(" ", "% .0d", 0);
    Tests.Expect("+", "%+.0d", 0);

    Tests.Expect("3f", "%x", 63u);
    Tests.Expect("0x3f", "%#x", 63u);
    Tests.Expect("3F", "%X", 63u);
    Tests.Expect("17", "%o", 15u);
    Tests.Expect("017", "%#o", 15u);
    Tests.Expect("0", "%#o", 0u);
    Tests.Expect("0", "%#.1o", 0u);
    Tests.Expect("01", "%#o", 1u);
    Tests.Expect("01", "%#.0o", 1u);
    Tests.Expect("01", "%#.1o", 1u);
    Tests.Expect("0001", "%#04o", 1u);
    Tests.Expect("  01", "%#04.0o", 1u);
    Tests.Expect("  01", "%#04.1o", 1u);
    Tests.Expect("0001", "%04o", 1u);
    Tests.Expect("   1", "%04.0o", 1u);
    Tests.Expect("   1", "%04.1o", 1u);

    Tests.Expect("0x0p+0", "%.0a", 0.0);
    Tests.Expect("0.000000e+00", "%e", 0.0);
    Tests.Expect("0.000000", "%f", 0.0);
    Tests.Expect("0", "%g", 0.0);
    Tests.Expect("0.00000", "%#g", 0.0);
    Tests.Expect("0x0p+0", "%.0la", 0.0);
    Tests.Expect("0.000000e+00", "%le", 0.0);
    Tests.Expect("0.000000", "%lf", 0.0);
    Tests.Expect("0", "%lg", 0.0);
    Tests.Expect("0.00000", "%#lg", 0.0);

    Tests.Expect("1.100000", "%f", 1.1);
    Tests.Expect("1.200000", "%f", 1.2);
    Tests.Expect("1.300000", "%f", 1.3);
    Tests.Expect("1.400000", "%f", 1.4);
    Tests.Expect("1.500000", "%f", 1.5);
    Tests.Expect("1.0613", "%.4f", 1.06125);
    Tests.Known("halfway rounding", "1.0312", "1.0313", "%.4f", 1.03125);
    Tests.Expect("1.38", "%.2f", 1.375);
    Tests.Expect("1.4", "%.1f", 1.375);
    Tests.Expect("1.4", "%.1lf", 1.375);
    Tests.Expect("1.100000000000000", "%.15f", 1.1);
    Tests.Expect("1.1000000000000001", "%.16f", 1.1);
    Tests.Expect("1.10000000000000009", "%.17f", 1.1);
    Tests.Expect("1.50e+06", "%.2e", 1500001.0);
    Tests.Known("halfway rounding", "1.50e+06", "1.51e+06", "%.2e", 1505000.0);
    Tests.Expect("1.51e+06", "%.2e", 1505000.00000095367431640625);
    Tests.Expect("1.51e+06", "%.2e", 1505001.0);
    Tests.Expect("1.51e+06", "%.2e", 1506000.0);
    Tests.Expect("1.23456789012345", "%.15g", 1.23456789012345);
    Tests.Expect("0.0001", "%g", 0.0001);
    Tests.Expect("1e-05", "%g", 0.00001);
    Tests.Expect("123456", "%g", 123456.0);
    Tests.Expect("1.23457e+06", "%g", 1234567.0);
    Tests.Expect("1234567", "%.7g", 1234567.0);
    Tests.Expect("1.234568e+07", "%.7g", 12345678.0);
    for (int Precision = 8; Precision <= 11; ++Precision)
    {
        Tests.Expect("0.1", "%.*g", Precision, 0.1);
    }
    Tests.Expect("3.141592653589793", "%.15f", 3.141592653589793);
    Tests.Expect("0x1.0000p+0", "%.4a", 1.0);
    Tests.Expect("123456", "%d", 123456);
    Tests.Expect("hell", "%.4s", "hello");
    Tests.Expect("", "%.0s", "goodbye");
}

template <class Suite>
void TestPalandCases(Suite &Tests)
{
    Tests.Expect("3 -1000 test", "%d %d %s", 3, -1000, "test");
    Tests.Expect("53000atest-20 bit", "%u%u%ctest%d %s", 5u, 3000u, 'a', -20, "bit");
    Tests.Expect("This", "%.4s", "This is a test");
    Tests.Expect("test", "%.4s", "test");
    Tests.Expect("foo", "%.3s", "foobar");
    Tests.Expect("123", "%.7s", "123");
    Tests.Expect("", "%.7s", "");
    Tests.Expect("1234ab", "%.4s%.2s", "123456", "abcdef");
    Tests.Expect("123", "%.*s", 3, "123456");
    Tests.Expect("%", "%%");
    Tests.Expect("%d", "%%d");
    Tests.Expect("%%", "%%%%");
    Tests.Expect("100%", "%d%%", 100);
    Tests.Expect("%42%", "%%%d%%", 42);
    char Letters[3] = { 'a', 'b', 'c' };
    Tests.Expect("ab", "%.2s", Letters);
    Tests.Expect("abc", "%.3s", Letters);
    Tests.Expect("", "%.0s", Letters);
    Tests.Expect("", "%.*s", 0, Letters);
    Tests.Expect("   ab", "%5.2s", Letters);
    Tests.Expect("abc  ", "%-5.3s", Letters);

    Tests.Expect("     00042", "%*.*d", 10, 5, 42);
    Tests.Expect("00042     ", "%-*.*d", 10, 5, 42);
    Tests.Expect("       Hel", "%*.*s", 10, 3, "Hello");
    Tests.Expect("Hel       ", "%-*.*s", 10, 3, "Hello");
    Tests.Expect("      3.14", "%*.*f", 10, 2, 3.14159);
    Tests.Expect("3.14      ", "%-*.*f", 10, 2, 3.14159);
    Tests.Expect("0000003.14", "%0*.*f", 10, 2, 3.14159);
    Tests.Expect("-005", "%04d", -5);
    Tests.Expect("4294966272", "%u", 4294966272u);
    Tests.Expect("165140", "%o", 60000u);
    Tests.Expect("37777777001", "%o", 4294966785u);
    Tests.Expect("edcb5433", "%x", 3989525555u);
    Tests.Expect("EDCB5433", "%X", 3989525555u);
    Tests.Expect("1110101001100000", "%b", 60000u);
    Tests.Expect("101111000110000101001110", "%lb", 12345678ul);
    Tests.Expect("0b110", "%#b", 6u);
    Tests.Expect("0b00000101", "%#010b", 5u);
    Tests.Expect("0b11111111", "%#010b", 255u);
    Tests.Expect("0b011111111", "%#011b", 255u);
    Tests.Expect("0b110", "%#llb", 6ull);
    Tests.Expect("00000000000000000777", "%#020o", 511u);
    Tests.Expect("0x00000000001234abcd", "%#020x", 305441741u);
    Tests.Expect("0X0000000000EDCB5433", "%#020X", 3989525555u);
    Tests.Known("#32", "0", "256", "%hhd", 256);
    Tests.Known("#32", "-1", "255", "%hhd", 255);
    Tests.Known("#32", "127", "-129", "%hhd", -129);
    Tests.Known("#32", "0", "65536", "%hu", 65536);
    Tests.Known("#32", "-1", "65535", "%hd", 65535);
    Tests.Known("#32", "2345", "12345", "%hx", 0x12345);
    Tests.Compare("%+040d", 5);
    Tests.Compare("%#040x", 255u);
    Tests.Compare("%-50.40d", 5);
    Tests.Compare("%.35ld", 123456789L);
    Tests.Compare("%040lld", -5LL);
    Tests.Compare("%#040llx", 0x123456789abcdefULL);
    Tests.Compare("%040.1f", -5.5);
    Tests.Compare("%+040.1e", 5.5);
    Tests.Compare("%040E", -5.5);
    Tests.Compare("%+040.3g", 5.5);
    Tests.Compare("%040g", 1e100);

    Tests.Known("halfway rounding", "0.2", "0.3", "%.1f", 0.25);
    Tests.Expect("0.8", "%.1f", 0.75);
    Tests.Known("halfway rounding", "2", "3", "%.0f", 2.5);
    Tests.Expect("4", "%.0f", 3.5);
    const char *const Tiny[] =
    {
        "1e-23", "1.4e-23", "1.38e-23", "1.381e-23", "1.3807e-23", "1.38065e-23",
        "1.380652e-23", "1.3806516e-23", "1.38065157e-23", "1.380651569e-23",
        "1.3806515690e-23", "1.38065156900e-23"
    };
    int Places = 0;
    for (const char *Expected : Tiny)
    {
        Tests.Expect(Expected, "%.*e", Places, 1.380651569e-23);
        ++Places;
    }
    Tests.Expect("999999", "%g", 999999.0);
    Tests.Expect("1e+06", "%g", 1000000.0);
    Tests.Expect("123", "%.3g", 123.0);
    Tests.Expect("1.23e+03", "%.3g", 1234.0);
    Tests.Expect("1e+100", "%g", 1e100);
    Tests.Expect("1E-100", "%G", 1e-100);
    Tests.Expect("-1.5E+300", "%G", -1.5e300);
}
