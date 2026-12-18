// stb_sprintf - v1.10 - public domain snprintf() implementation
// originally by Jeff Roberts / RAD Game Tools, 2015/10/20
// http://github.com/nothings/stb
//
// allowed types:  sc uidBboXx p AaGgEeFf n
// lengths      :  hh h ll j z t I64 I32 I
//
// Contributors:
//    Fabian "ryg" Giesen (reformatting)
//    github:aganm (attribute format)
//
// Contributors (bugfixes):
//    github:d26435
//    github:trex78
//    github:account-login
//    Jari Komppa (SI suffixes)
//    Rohit Nirmal
//    Marcin Wojdyr
//    Leonard Ritter
//    Stefano Zanotti
//    Adam Allison
//    Arvid Gerstmann
//    Markus Kolb
//
// LICENSE:
//
//   See end of file for license information.

#ifndef STB_SPRINTF_H_INCLUDE
#define STB_SPRINTF_H_INCLUDE

/*
Single file sprintf replacement.

Originally written by Jeff Roberts at RAD Game Tools - 2015/10/20.
Hereby placed in public domain.

This is a full sprintf replacement that supports everything that
the C runtime sprintfs support, including float/double, 64-bit integers,
hex floats, field parameters (%*.*d stuff), length reads backs, etc.

Why would you need this if sprintf already exists?  Well, first off,
it's *much* faster (see below). It's also much smaller than the CRT
versions code-space-wise. We've also added some simple improvements
that are super handy (commas in thousands, callbacks at buffer full,
for example). Finally, the format strings for MSVC and GCC differ
for 64-bit integers (among other small things), so this lets you use
the same format strings in cross platform code.

It uses the standard single file trick of being both the header file
and the source itself. If you just include it normally, you just get
the header file function definitions. To get the code, you include
it from a C or C++ file and define STB_SPRINTF_IMPLEMENTATION first.

The formatter uses stdarg macros and fixed-size copies. Some targets
need compiler runtime helpers for 64-bit integer arithmetic.

It compiles to roughly 8K with float support, and 4K without.
As a comparison, when using MSVC static libs, calling sprintf drags
in 16K.

API:
====
int stbsp_sprintf( char * buf, char const * fmt, ... )
int stbsp_snprintf( char * buf, size_t count, char const * fmt, ... )
  count includes the terminator. A zero count only measures the formatted
  length and permits a null destination. A nonzero count terminates the output.

int stbsp_vsprintf( char * buf, char const * fmt, va_list va )
int stbsp_vsnprintf( char * buf, size_t count, char const * fmt, va_list va )
  The va_list forms use the same capacity and return conventions. The return
  value excludes the terminator and counts even the characters that did not fit.

int stbsp_vsprintfcb( STBSP_SPRINTFCB * callback, void * user, char * buf, char const * fmt, va_list va )
    typedef char * STBSP_SPRINTFCB( char const * buf, void * user, int len );
  Convert into a buffer, calling back every STB_SPRINTF_MIN chars.
  Your callback can then copy the chars out, print them or whatever.
  This function is actually the workhorse for everything else.
  The buffer you pass in must hold at least STB_SPRINTF_MIN characters.
    // you return the next buffer to use or 0 to stop converting

void stbsp_set_separators( char comma, char period )
  Set the comma and period characters to use.

FLOATS/DOUBLES:
===============
For %e, %f and %g, decimal conversion rounds to nearest, with ties to
an even last digit. It computes up to 18 significant digits. Additional
places are filled with zeros, not the full decimal expansion. Use %.17g
to round-trip a finite IEEE double through a correctly rounded parser.
The default %g precision is six significant digits.

If you don't need float or doubles at all, define STB_SPRINTF_NOFLOAT
and you'll save 4K of code space.

64-BIT INTS:
============
This library also supports 64-bit integers and you can use MSVC style or
GCC style indicators (%I64d or %lld).  It supports the C99 specifiers
for size_t and ptr_diff_t (%jd %zd) as well.

EXTRAS:
=======
Like some GCCs, for integers and floats, you can use a ' (single quote)
specifier and commas will be inserted on the thousands: "%'d" on 12345
would print 12,345.

Compilers that check printf formats may warn about extensions such as '
and $. Define STB_SPRINTF_NO_FORMAT_CHECK before the first include to
omit the printf attribute on stbsp_sprintf and stbsp_snprintf.

For integers and floats, you can use a "$" specifier and the number
will be converted to float and then divided to get kilo, mega, giga or
tera and then printed, so "%$d" 1000 is "1.0 k", "%$.2d" 2536000 is
"2.53 M", etc. For byte values, use two $:s, like "%$$d" to turn
2536000 to "2.42 Mi". If you prefer JEDEC suffixes to SI ones, use three
$:s: "%$$$d" -> "2.42 M". To remove the space between the number and the
suffix, add "_" specifier: "%_$d" -> "2.53M".

In addition to octal and hexadecimal conversions, you can print
integers in binary: "%b" for 256 would print 100.

PERFORMANCE vs MSVC 2008 32-/64-bit (GCC is even slower than MSVC):
===================================================================
"%d" across all 32-bit ints (4.8x/4.0x faster than 32-/64-bit MSVC)
"%24d" across all 32-bit ints (4.5x/4.2x faster)
"%x" across all 32-bit ints (4.5x/3.8x faster)
"%08x" across all 32-bit ints (4.3x/3.8x faster)
"%f" across e-10 to e+10 floats (7.3x/6.0x faster)
"%e" across e-10 to e+10 floats (8.1x/6.0x faster)
"%g" across e-10 to e+10 floats (10.0x/7.1x faster)
"%f" for values near e-300 (7.9x/6.5x faster)
"%f" for values near e+300 (10.0x/9.1x faster)
"%e" for values near e-300 (10.1x/7.0x faster)
"%e" for values near e+300 (9.2x/6.0x faster)
"%.320f" for values near e-300 (12.6x/11.2x faster)
"%a" for random values (8.6x/4.3x faster)
"%I64d" for 64-bits with 32-bit values (4.8x/3.4x faster)
"%I64d" for 64-bits > 32-bit values (4.9x/5.5x faster)
"%s%s%s" for 64 char strings (7.1x/7.3x faster)
"...512 char string..." ( 35.0x/32.5x faster!)
*/

#ifdef STB_SPRINTF_STATIC
#define STBSP__PUBLICDEC static
#define STBSP__PUBLICDEF static
#elif defined(__cplusplus)
#define STBSP__PUBLICDEC extern "C"
#define STBSP__PUBLICDEF extern "C"
#else
#define STBSP__PUBLICDEC extern
#define STBSP__PUBLICDEF
#endif

// The destination must not overlap the format or input strings.
#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
#define STBSP__RESTRICT restrict
#else
#define STBSP__RESTRICT
#endif

#if !defined(STB_SPRINTF_NO_FORMAT_CHECK) && defined(__has_attribute)
 #if __has_attribute(format)
   #define STBSP__ATTRIBUTE_FORMAT(fmt,va) __attribute__((format(printf,fmt,va)))
 #endif
#endif

#ifndef STBSP__ATTRIBUTE_FORMAT
#define STBSP__ATTRIBUTE_FORMAT(fmt,va)
#endif

#ifdef _MSC_VER
#define STBSP__NOTUSED(v)  (void)(v)
#else
#define STBSP__NOTUSED(v)  (void)sizeof(v)
#endif

#include <stdarg.h> // for va_arg(), va_list()
#include <stddef.h> // size_t, ptrdiff_t

#ifndef STB_SPRINTF_MIN
#define STB_SPRINTF_MIN 512 // how many characters per callback
#endif
typedef char *STBSP_SPRINTFCB(const char *buf, void *user, int len);

#ifndef STB_SPRINTF_DECORATE
#define STB_SPRINTF_DECORATE(name) stbsp_##name // define this before including if you want to change the names
#endif

STBSP__PUBLICDEC int STB_SPRINTF_DECORATE(vsprintf)(char * STBSP__RESTRICT buf, char const * STBSP__RESTRICT fmt, va_list va);
STBSP__PUBLICDEC int STB_SPRINTF_DECORATE(vsnprintf)(char * STBSP__RESTRICT buf, size_t count, char const * STBSP__RESTRICT fmt, va_list va);
STBSP__PUBLICDEC int STB_SPRINTF_DECORATE(sprintf)(char * STBSP__RESTRICT buf, char const * STBSP__RESTRICT fmt, ...) STBSP__ATTRIBUTE_FORMAT(2,3);
STBSP__PUBLICDEC int STB_SPRINTF_DECORATE(snprintf)(char * STBSP__RESTRICT buf, size_t count, char const * STBSP__RESTRICT fmt, ...) STBSP__ATTRIBUTE_FORMAT(3,4);

STBSP__PUBLICDEC int STB_SPRINTF_DECORATE(vsprintfcb)(STBSP_SPRINTFCB *callback, void *user, char * STBSP__RESTRICT buf, char const * STBSP__RESTRICT fmt, va_list va);
STBSP__PUBLICDEC void STB_SPRINTF_DECORATE(set_separators)(char comma, char period);

#endif // STB_SPRINTF_H_INCLUDE

#ifdef STB_SPRINTF_IMPLEMENTATION

#include <limits.h> // INT_MAX

#define stbsp__uint32 unsigned int
#define stbsp__int32 signed int

#ifdef _MSC_VER
#define stbsp__uint64 unsigned __int64
#define stbsp__int64 signed __int64
#else
#define stbsp__uint64 unsigned long long
#define stbsp__int64 signed long long
#endif

#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L) || (defined(__cplusplus) && __cplusplus >= 201103L) || (defined(_MSC_VER) && _MSC_VER >= 1600)
#include <stdint.h>
#endif

#ifndef stbsp__uintptr
#if defined(UINTPTR_MAX)
#define stbsp__uintptr uintptr_t
#elif defined(__UINTPTR_TYPE__)
#define stbsp__uintptr __UINTPTR_TYPE__
#else
#define stbsp__uintptr size_t
#endif
#endif

#if defined(_WIN64) || defined(__LP64__) || (defined(UINTPTR_MAX) && UINTPTR_MAX > 0xffffffffU)
#define STBSP__WORD_BYTES 8
#else
#define STBSP__WORD_BYTES 4
#endif

#ifndef STB_SPRINTF_MSVC_MODE // used for MSVC2013 and earlier (MSVC2015 matches GCC)
#if defined(_MSC_VER) && (_MSC_VER < 1900)
#define STB_SPRINTF_MSVC_MODE
#endif
#endif

#ifndef STB_SPRINTF_NOFLOAT
// Leave room before the digits for separators and a decimal point.
// The converter writes backwards from here in eight-digit chunks.
#define STBSP__DIGIT_SPACE 32
// Nonnegative precision counts decimal places; negative precision requests -precision significant digits.
static stbsp__int32 stbsp__real_to_str(char const **OutStart, stbsp__uint32 *OutLen, char *Out, int *OutDecimalPos, double value, int precision);
static stbsp__int32 stbsp__real_to_parts(stbsp__uint64 *OutFraction, int *OutExponent, double value);
#define STBSP__SPECIAL 0x7000
#endif

static char stbsp__period = '.';
static char stbsp__comma = ',';

STBSP__PUBLICDEF void STB_SPRINTF_DECORATE(set_separators)(char pcomma, char pperiod)
{
   stbsp__period = pperiod;
   stbsp__comma = pcomma;
}

#define STBSP__LEFTJUST 1
#define STBSP__LEADINGPLUS 2
#define STBSP__LEADINGSPACE 4
#define STBSP__LEADING_0X 8
#define STBSP__LEADINGZERO 16
#define STBSP__INTMAX 32
#define STBSP__TRIPLET_COMMA 64
#define STBSP__NEGATIVE 128
#define STBSP__HALFWIDTH 256
#define STBSP__METRIC_SUFFIX 512
#define STBSP__METRIC_1024 (STBSP__METRIC_SUFFIX << 1)
#define STBSP__METRIC_JEDEC (STBSP__METRIC_1024 << 1)
#define STBSP__METRIC_NOSPACE 4096

#if defined(_MSC_VER)
#define STBSP__INLINE __forceinline
#define STBSP__NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define STBSP__INLINE __inline__ __attribute__((__always_inline__))
#define STBSP__NOINLINE __attribute__((__noinline__))
#else
#define STBSP__INLINE
#define STBSP__NOINLINE
#endif

// Both char and short arrive through the default argument promotions as int.
static int stbsp__narrow_int(int value, char const *length, int bSigned)
{
   if (length[1] == 'h')
   {
      return bSigned ? (signed char)value : (unsigned char)value;
   }
   return bSigned ? (short)value : (unsigned short)value;
}

static char const *stbsp__parse_number(char const *src, int *OutValue)
{
   int value = 0;
   while ((unsigned)(*src - '0') < 10)
   {
      value = value * 10 + (*src - '0');
      ++src;
   }
   *OutValue = value;
   return src;
}

static void stbsp__lead_sign(stbsp__uint32 fl, char *Out)
{
   Out[0] = (char)((fl & (STBSP__NEGATIVE | STBSP__LEADINGSPACE | STBSP__LEADINGPLUS)) != 0);
   Out[1] = (fl & STBSP__NEGATIVE) ? '-' : (fl & STBSP__LEADINGPLUS) ? '+' : ' ';
}

#if defined(_MSC_VER) && !defined(__SIZEOF_INT128__) && (defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC))
#include <intrin.h>
#endif

// ASan tracks the end of each string object, not just the end of its page.
#if defined(__SANITIZE_ADDRESS__) && __SANITIZE_ADDRESS__
#define STBSP__BYTE_SCAN
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define STBSP__BYTE_SCAN
#endif
#endif

// A fixed-size copy can use a word transfer without promising alignment.
#if defined(__clang__) || defined(__GNUC__)
#define stbsp__copy_fixed __builtin_memcpy
#elif defined(_MSC_VER)
#include <string.h>
#pragma intrinsic(memcpy)
#define stbsp__copy_fixed memcpy
#endif

#ifdef stbsp__copy_fixed
#define stbsp__copy4(Out, Src) stbsp__copy_fixed((Out), (Src), 4)
#define stbsp__copy8(Out, Src) stbsp__copy_fixed((Out), (Src), 8)
#else
static void stbsp__copy4(char *Out, char const *src)
{
   Out[0] = src[0];
   Out[1] = src[1];
   Out[2] = src[2];
   Out[3] = src[3];
}

static void stbsp__copy8(void *Out, void const *src)
{
   stbsp__copy4((char *)Out, (char const *)src);
   stbsp__copy4((char *)Out + 4, (char const *)src + 4);
}
#endif

static void stbsp__write_digit_pair(char *Out, stbsp__uint32 pair)
{
   static char const digits[] =
      "00010203040506070809101112131415161718192021222324"
      "25262728293031323334353637383940414243444546474849"
      "50515253545556575859606162636465666768697071727374"
      "75767778798081828384858687888990919293949596979899";
#if defined(stbsp__copy_fixed) && !defined(STB_SPRINTF_NOUNALIGNED)
   stbsp__copy_fixed(Out, digits + pair * 2, 2);
#else
   Out[0] = digits[pair * 2];
   Out[1] = digits[pair * 2 + 1];
#endif
}

#ifndef STBSP__BYTE_SCAN
static int stbsp__is_scan_aligned(char const *src, char const *dest, stbsp__uint32 width)
{
   stbsp__uintptr address = (stbsp__uintptr)src;
#ifdef STB_SPRINTF_NOUNALIGNED
   address |= (stbsp__uintptr)dest;
#else
   STBSP__NOTUSED(dest);
#endif
   return (address & (width - 1)) == 0;
}

static stbsp__uint32 stbsp__read32(char const *src)
{
   stbsp__uint32 value;
   stbsp__copy4((char *)&value, src);
   return value;
}
#endif

#if !defined(STBSP__BYTE_SCAN) || STBSP__WORD_BYTES == 4
static void stbsp__write32(char *Out, stbsp__uint32 value)
{
   stbsp__copy4(Out, (char const *)&value);
}
#endif

#if STBSP__WORD_BYTES == 8
static void stbsp__write64(char *Out, stbsp__uint64 value)
{
   stbsp__copy8(Out, &value);
}
#endif

// Keep short loops compact.
#if defined(_MSC_VER) && !defined(__clang__) && _MSC_VER >= 1900
#define STBSP__NO_UNROLL_LOOP_START __pragma(loop(no_vector))
#elif defined(__clang__) && (__clang_major__ >= 4 || (__clang_major__ == 3 && __clang_minor__ >= 5))
#define STBSP__NO_UNROLL_LOOP_START _Pragma("clang loop unroll(disable)") _Pragma("clang loop vectorize(disable)")
#elif defined(__GNUC__) && __GNUC__ >= 14
#define STBSP__NO_UNROLL_LOOP_START _Pragma("GCC unroll 0") _Pragma("GCC novector")
#else
#define STBSP__NO_UNROLL_LOOP_START
#endif

#if defined(stbsp__copy_fixed) && !defined(STB_SPRINTF_NOUNALIGNED)
static STBSP__NOINLINE char *stbsp__copy_long(char *Out, char const *src, stbsp__uint32 count)
{
   char *const end = Out + count;
   char const *const last = src + count - 16;
   STBSP__NO_UNROLL_LOOP_START
   do
   {
      stbsp__copy_fixed(Out, src, 16);
      Out += 16;
      src += 16;
   } while (src < last);
   stbsp__copy_fixed(end - 16, last, 16);
   return end;
}
#endif

static STBSP__INLINE char *stbsp__copy_bytes(char *Out, char const *src, stbsp__uint32 count)
{
#if defined(stbsp__copy_fixed) && !defined(STB_SPRINTF_NOUNALIGNED)
   // The first and last stores may overlap but never extend past the field.
   if (count > 16)
   {
      return stbsp__copy_long(Out, src, count);
   }
   if (count >= 8)
   {
      stbsp__copy8(Out, src);
      stbsp__copy8(Out + count - 8, src + count - 8);
   }
   else if (count >= 4)
   {
      stbsp__copy4(Out, src);
      stbsp__copy4(Out + count - 4, src + count - 4);
   }
   else if (count)
   {
      if (count >= 2)
      {
         stbsp__copy_fixed(Out, src, 2);
      }
      Out[count - 1] = src[count - 1];
   }
   return Out + count;
#else
   while (count)
   {
      *Out++ = *src++;
      --count;
   }
   return Out;
#endif
}

// Prefixes, suffixes and fill tails fit in seven bytes. Count down to avoid a memcpy call.
static STBSP__INLINE void stbsp__copy_tail(char *Out, char const *src, stbsp__uint32 count)
{
   STBSP__NO_UNROLL_LOOP_START
   while (count)
   {
      --count;
      Out[count] = src[count];
   }
}

// Share the fill loop and keep its pattern variable so Clang doesn't call memset.
static STBSP__NOINLINE char *stbsp__fill_pattern(char *Out, stbsp__uint32 pattern, stbsp__uint32 count)
{
   char *const end = Out + count;
   stbsp__uint32 const tail = count & (STBSP__WORD_BYTES - 1);
   stbsp__uint32 words = count / STBSP__WORD_BYTES;
#if STBSP__WORD_BYTES == 8
   stbsp__uint64 const pair = ((stbsp__uint64)pattern << 32) | pattern;
   char const *const bytes = (char const *)&pair;
#else
   char const *const bytes = (char const *)&pattern;
#endif
   while (words)
   {
#if STBSP__WORD_BYTES == 8
      stbsp__write64(Out, pair);
#else
      stbsp__write32(Out, pattern);
#endif
      Out += STBSP__WORD_BYTES;
      --words;
   }
   stbsp__copy_tail(Out, bytes, tail);
   return end;
}

static char *stbsp__fill_chars(char *Out, char value, stbsp__uint32 count)
{
#ifdef STB_SPRINTF_NOUNALIGNED
   while (count && ((stbsp__uintptr)Out & (STBSP__WORD_BYTES - 1)))
   {
      *Out++ = value;
      --count;
   }
#endif
   return stbsp__fill_pattern(Out, (unsigned char)value * 0x01010101u, count);
}

// A comma can occupy any of the four byte positions in the repeating group.
static char *stbsp__fill_zero_groups(char *Out, stbsp__uint32 comma, stbsp__uint32 count)
{
   stbsp__uint32 pattern = 0x30303030;
   char *const digits = (char *)&pattern;
#ifdef STB_SPRINTF_NOUNALIGNED
   while (count && ((stbsp__uintptr)Out & (STBSP__WORD_BYTES - 1)))
   {
      *Out++ = comma == 0 ? stbsp__comma : '0';
      comma = (comma - 1) & 3;
      --count;
   }
#endif
   digits[comma] = stbsp__comma;
   return stbsp__fill_pattern(Out, pattern, count);
}

// Write backwards in eight-digit blocks, leaving the leading block unpadded.
static char *stbsp__write_decimal(char *OutEnd, stbsp__uint64 value)
{
   for (;;)
   {
      char *const block = OutEnd - 8;
      stbsp__uint32 n, pair;
      if (value >= 100000000)
      {
         n = (stbsp__uint32)(value % 100000000);
         value /= 100000000;
#if STBSP__WORD_BYTES == 8 && !defined(STB_SPRINTF_NOUNALIGNED)
         stbsp__write64(block, 0x3030303030303030ULL);
#else
         stbsp__fill_chars(block, '0', 8);
#endif
      }
      else
      {
         n = (stbsp__uint32)value;
         value = 0;
      }
      do
      {
         OutEnd -= 2;
         pair = n % 100;
         stbsp__write_digit_pair(OutEnd, pair);
         n /= 100;
      } while (n);
      if (!value)
      {
         return OutEnd + (pair < 10);
      }
      OutEnd = block;
   }
}

// The integer part includes any implied zeros following the stored digits.
static char *stbsp__group_digits(char *Out, char const *src, stbsp__uint32 count, stbsp__uint32 integer_digits)
{
   stbsp__uint32 left = (integer_digits - 1) % 3 + 1;
   STBSP__NO_UNROLL_LOOP_START
   while (1)
   {
      *Out = *src;
      ++Out;
      ++src;
      --count;
      if (!count)
      {
         break;
      }
      --left;
      if (!left)
      {
         *Out = stbsp__comma;
         ++Out;
         left = 3;
      }
   }
   return Out;
}

#ifndef STB_SPRINTF_NOFLOAT
static void stbsp__write_exponent(char *Out, char marker, int exponent, unsigned minimum)
{
   unsigned const value = (unsigned)(exponent < 0 ? -exponent : exponent);
   unsigned size = value >= 1000 ? 4 : value >= 100 ? 3 : value >= 10 ? 2 : 1;
   if (size < minimum)
   {
      size = minimum;
   }
   Out[0] = (char)(size + 2);
   Out[1] = marker;
   Out[2] = exponent < 0 ? '-' : '+';
   if (size == 1)
   {
      Out[3] = (char)('0' + value);
   }
   else
   {
      stbsp__write_digit_pair(Out + size + 1, value % 100);
      if (size == 3)
      {
         Out[3] = (char)('0' + value / 100);
      }
      else if (size == 4)
      {
         stbsp__write_digit_pair(Out + 3, value / 100);
      }
   }
}
#endif

#undef stbsp__copy4

#ifndef STBSP__BYTE_SCAN
#if STBSP__WORD_BYTES == 8 && defined(stbsp__copy_fixed) && !defined(_M_ARM64EC) && \
   (defined(__SSE2__) || (defined(_M_X64) && !defined(__clang__)))
#include <emmintrin.h>
typedef __m128i StbspBlock;
typedef unsigned StbspMask;
#define STBSP__SSE2

static STBSP__INLINE StbspMask stbsp__stops(StbspBlock bytes, int bLiteral)
{
   __m128i matches = _mm_cmpeq_epi8(bytes, _mm_setzero_si128());
   if (bLiteral)
   {
      matches = _mm_or_si128(matches, _mm_cmpeq_epi8(bytes, _mm_set1_epi8('%')));
   }
   return (unsigned)_mm_movemask_epi8(matches);
}

static STBSP__INLINE StbspMask stbsp__stops32(stbsp__uint32 word, int bLiteral)
{
   return stbsp__stops(_mm_cvtsi32_si128((int)word), bLiteral) & 15;
}

static STBSP__INLINE unsigned stbsp__first_stop(StbspMask hits)
{
#if defined(_MSC_VER) && !defined(__clang__)
   unsigned long bit;
   _BitScanForward(&bit, hits);
   return bit & 15;
#else
   return (unsigned)__builtin_ctz(hits);
#endif
}

#define stbsp__copy_block(Out, Src) stbsp__copy_fixed((Out), (Src), sizeof(StbspBlock))
#else
typedef stbsp__uint64 StbspBlock;
typedef stbsp__uint64 StbspMask;

static STBSP__INLINE StbspMask stbsp__stops(StbspBlock bytes, int bLiteral)
{
   StbspMask matches = bytes - 0x0101010101010101ULL;
   if (bLiteral)
   {
      matches |= (bytes ^ 0x2525252525252525ULL) - 0x0101010101010101ULL;
   }
   return matches & ~bytes & 0x8080808080808080ULL;
}

static STBSP__INLINE StbspMask stbsp__stops32(stbsp__uint32 word, int bLiteral)
{
   return (stbsp__uint32)stbsp__stops(word, bLiteral);
}

#define stbsp__copy_block stbsp__copy8
#endif

// Start on a four-byte boundary. Literal scans copy up to '%' or NUL; %s scans
// only count bytes. Leave a partial callback word to the byte loop in vsprintfcb.
static STBSP__INLINE char const *stbsp__scan_words(char *Out, char const *src, stbsp__uint32 available, int bLiteral)
{
   StbspMask hits;
   for (;;)
   {
      stbsp__uint32 word;
#if STBSP__WORD_BYTES == 8
      unsigned const width = sizeof(StbspBlock);
      if (stbsp__is_scan_aligned(src, Out, width))
      {
         while (available >= width)
         {
            StbspBlock bytes;
            stbsp__copy_block(&bytes, src);
            hits = stbsp__stops(bytes, bLiteral);
            if (hits)
            {
               goto found;
            }
            if (bLiteral)
            {
               stbsp__copy_block(Out, &bytes);
               Out += width;
            }
            src += width;
            available -= width;
         }
      }
#endif
      if (available < 4)
      {
         break;
      }
#ifdef STBSP__SSE2
      // An aligned pair gets a short literal to the vector boundary in one copy.
      if (bLiteral && stbsp__is_scan_aligned(src, Out, 8) && available >= 8)
      {
         stbsp__uint64 pair;
         stbsp__copy8(&pair, src);
         hits = stbsp__stops(_mm_cvtsi64_si128((stbsp__int64)pair), 1) & 255;
         if (hits)
         {
            goto found;
         }
         stbsp__copy8(Out, &pair);
         Out += 8;
         src += 8;
         available -= 8;
         continue;
      }
#endif
      word = stbsp__read32(src);
      hits = stbsp__stops32(word, bLiteral);
      if (hits)
      {
         goto found;
      }
      if (bLiteral)
      {
         stbsp__write32(Out, word);
         Out += 4;
      }
      src += 4;
      available -= 4;
   }
   if (!bLiteral)
   {
      while (available && *src)
      {
         --available;
         ++src;
      }
   }
   return src;

found:
#ifdef STBSP__SSE2
   if (hits & 1)
   {
      return src;
   }
   {
      unsigned const count = stbsp__first_stop(hits);
      if (bLiteral)
      {
         stbsp__copy_bytes(Out, src, count);
      }
      return src + count;
   }
#else
   while (available && *src && (!bLiteral || *src != '%'))
   {
      if (bLiteral)
      {
         *Out = *src;
         ++Out;
      }
      --available;
      ++src;
   }
   return src;
#endif
}

#undef stbsp__copy_block
#undef STBSP__SSE2
#endif

static stbsp__uint32 stbsp__strlen_limited(char const *s, stbsp__uint32 limit)
{
   char const *sn = s;

#ifndef STBSP__BYTE_SCAN
   // An aligned word can include bytes after the terminator but cannot straddle a page.
   while ((stbsp__uintptr)sn & 3)
   {
      if (!limit || !*sn)
      {
         return (stbsp__uint32)(sn - s);
      }
      ++sn;
      --limit;
   }

   sn = stbsp__scan_words(0, sn, limit, 0);
#else
   while (limit && *sn)
   {
      ++sn;
      --limit;
   }
#endif
   return (stbsp__uint32)(sn - s);
}

STBSP__PUBLICDEF int STB_SPRINTF_DECORATE(vsprintfcb)(STBSP_SPRINTFCB *callback, void *user, char * STBSP__RESTRICT buf, char const * STBSP__RESTRICT fmt, va_list va)
{
   static char hex[] = "0123456789abcdefxp";
   static char hexu[] = "0123456789ABCDEFXP";
   char *bf;
   char const *f;
   size_t tlen = 0;

   bf = buf;
   f = fmt;
   for (;;) {
      stbsp__int32 fw, pr, tz;
      char lead[8];
      char tail[8];
      stbsp__uint32 fl;
      char const *length;
      stbsp__uint32 zero_run = 0;
#ifndef STB_SPRINTF_NOFLOAT
      stbsp__uint32 zero_at = 0;
      int bGroupedZeros = 0;
#endif

      #define stbsp__chk_cb_buf(bytes)                     \
         do                                                \
         {                                                 \
            if (callback)                                  \
            {                                              \
               int const len = (int)(bf - buf);            \
               if (len >= STB_SPRINTF_MIN - (bytes))       \
               {                                           \
                  tlen += len;                             \
                  buf = callback(buf, user, len);          \
                  bf = buf;                                \
                  if (!bf)                                 \
                  {                                        \
                     goto done;                            \
                  }                                        \
               }                                           \
            }                                              \
         } while (0)
      #define stbsp__cb_buf_clamp(cl, v)                \
         cl = v;                                        \
         if (callback) {                                \
            int lg = STB_SPRINTF_MIN - (int)(bf - buf); \
            if (cl > lg)                                \
               cl = lg;                                 \
         }

      for (;;)
      {
         if (f[0] == 0)
         {
            goto endfmt;
         }
#ifndef STBSP__BYTE_SCAN
         if (f[0] != '%' && stbsp__is_scan_aligned(f, bf, 4))
         {
            int const available = callback ? STB_SPRINTF_MIN - (int)(bf - buf) : INT_MAX;
            char const *const next = stbsp__scan_words(bf, f, available, 1);
            bf += next - f;
            f = next;
            if (f[0] == 0)
            {
               goto endfmt;
            }
         }
#endif
         if (f[0] == '%')
         {
            break;
         }
         stbsp__chk_cb_buf(1);
         *bf = f[0];
         ++bf;
         ++f;
      }
      ++f;

      // ok, we have a percent, read the modifiers first
      fw = 0;
      pr = -1;
      fl = 0;
      tz = 0;

      if (f[0] >= 'a')
      {
         goto read_length;
      }
      // flags
      for (;;)
      {
         switch (f[0])
         {
         case '-':
            fl |= STBSP__LEFTJUST;
            break;
         case '+':
            fl |= STBSP__LEADINGPLUS;
            break;
         case ' ':
            fl |= STBSP__LEADINGSPACE;
            break;
         case '#':
            fl |= STBSP__LEADING_0X;
            break;
         case '\'':
            fl |= STBSP__TRIPLET_COMMA;
            break;
         case '$':
         {
            // Each '$' enables the next bit: SI, binary, then JEDEC.
            stbsp__uint32 const levels = fl & (STBSP__METRIC_SUFFIX | STBSP__METRIC_1024);
            fl |= STBSP__METRIC_SUFFIX | (levels << 1);
            break;
         }
         case '_':
            fl |= STBSP__METRIC_NOSPACE;
            break;
         case '0':
            fl |= STBSP__LEADINGZERO;
            break;
         default:
            goto flags_done;
         }
         ++f;
      }
   flags_done:

      // get the field width
      if (f[0] == '*') {
         fw = va_arg(va, int);
         fl |= (fw < 0) ? STBSP__LEFTJUST : 0;
         fw = (fw < 0 && fw >= -0x7fffffff) ? -fw : fw;
         ++f;
      } else {
         f = stbsp__parse_number(f, &fw);
      }
      // get the precision
      if (f[0] == '.') {
         ++f;
         if (f[0] == '*') {
            pr = va_arg(va, int);
            pr = (pr < 0) ? -1 : pr;
            ++f;
         } else {
            f = stbsp__parse_number(f, &pr);
         }
      }

   read_length:
      // %n needs the exact pointer type even when several lengths have the same width.
      length = f;
      switch (f[0]) {
      // are we halfwidth?
      case 'h':
         fl |= STBSP__HALFWIDTH;
         ++f;
         if (f[0] == 'h')
         {
            ++f;
         }
         break;
      // are we 64-bit (unix style)
      case 'l':
         fl |= ((sizeof(long) == 8) ? STBSP__INTMAX : 0);
         ++f;
         if (f[0] == 'l') {
            fl |= STBSP__INTMAX;
            ++f;
         }
         break;
      // are we 64-bit on intmax? (c99)
      case 'j':
         fl |= STBSP__INTMAX;
         ++f;
         break;
      // are we 64-bit on size_t or ptrdiff_t? (c99)
      case 'z':
         fl |= (sizeof(size_t) == 8) ? STBSP__INTMAX : 0;
         ++f;
         break;
      case 't':
         fl |= (sizeof(ptrdiff_t) == 8) ? STBSP__INTMAX : 0;
         ++f;
         break;
      // are we 64-bit (msft style)
      case 'I':
         if ((f[1] == '6') && (f[2] == '4')) {
            fl |= STBSP__INTMAX;
            f += 3;
         } else if ((f[1] == '3') && (f[2] == '2')) {
            f += 3;
         } else {
            fl |= ((sizeof(void *) == 8) ? STBSP__INTMAX : 0);
            ++f;
         }
         break;
      default: break;
      }

      // handle each replacement
      lead[0] = 0;
      tail[0] = 0;
      switch (f[0]) {
         #define STBSP__NUMSZ 72 // 64 binary digits and seven separators
         char num[STBSP__NUMSZ];
         char *s;
         char const *h;
         stbsp__uint32 l, n, cs;
         stbsp__uint64 n64;
#ifndef STB_SPRINTF_NOFLOAT
         double fv;
         stbsp__int32 dp;
#endif
         char const *sn;

      case 'c':
         num[0] = (char)va_arg(va, int);
         if (fw <= 1 && !callback)
         {
            *bf = num[0];
            ++bf;
            break;
         }
         s = num;
         l = 1;
         goto text;

      case 's':
         // get the string
         s = va_arg(va, char *);
         if (s == 0)
            s = (char *)"null";
         // get the length, limited to desired precision
         // always limit to ~0u chars since our counts are 32b
         l = stbsp__strlen_limited(s, (pr >= 0) ? (stbsp__uint32)pr : ~0u);
      text:
         pr = 0;
         cs = 0;
         goto scopy;

      case 'n':
      {
         size_t const count = tlen + (size_t)(bf - buf);
         switch (length[0])
         {
         case 'h':
            if (length[1] == 'h')
            {
               *va_arg(va, signed char *) = (signed char)count;
            }
            else
            {
               *va_arg(va, short *) = (short)count;
            }
            break;
         case 'l':
            if (length[1] == 'l')
            {
               *va_arg(va, stbsp__int64 *) = count;
            }
            else
            {
               *va_arg(va, long *) = (long)count;
            }
            break;
         case 'j':
#ifdef INTMAX_MAX
            *va_arg(va, intmax_t *) = count;
#else
            *va_arg(va, stbsp__int64 *) = count;
#endif
            break;
         case 'I':
            if (length[1] == '6')
            {
               *va_arg(va, stbsp__int64 *) = count;
               break;
            }
            if (length[1] == '3')
            {
               *va_arg(va, int *) = (int)count;
               break;
            }
            // fall through
         case 'z': // ptrdiff_t is the signed counterpart of size_t on the supported ABIs.
         case 't':
            *va_arg(va, ptrdiff_t *) = (ptrdiff_t)count;
            break;
         default:
            *va_arg(va, int *) = (int)count;
            break;
         }
         break;
      }

#ifdef STB_SPRINTF_NOFLOAT
      case 'A':              // float
      case 'a':              // hex float
      case 'G':              // float
      case 'g':              // float
      case 'E':              // float
      case 'e':              // float
      case 'F':              // float
      case 'f':              // float
         va_arg(va, double); // eat it
         s = (char *)"No float";
         l = 8;
         goto text;
#else
      case 'A': // hex float
      case 'a': // hex float
         h = (f[0] == 'A') ? hexu : hex;
         fv = va_arg(va, double);
         if (stbsp__real_to_parts(&n64, &dp, fv))
         {
            fl |= STBSP__NEGATIVE;
         }
         if (dp == 2047 - 1023)
         {
            goto doafloat;
         }

         // Six hex digits cover 24 fraction bits. Use all 52 if any lower bit is set.
         pr = (pr >= 0) ? pr : ((n64 & 0x0fffffff) ? 13 : 6);
         s = num + STBSP__DIGIT_SPACE;

         stbsp__lead_sign(fl, lead);

         if (dp == -1023)
            dp = (n64) ? -1022 : 0;
         else
            n64 |= (((stbsp__uint64)1) << 52);
         n64 <<= (64 - 56);
         if (pr < 15)
            n64 += ((((stbsp__uint64)8) << 56) >> (pr * 4));
// add leading chars

#ifdef STB_SPRINTF_MSVC_MODE
         *s++ = '0';
         *s++ = h[16];
#else
         lead[1 + lead[0]] = '0';
         lead[2 + lead[0]] = h[16];
         lead[0] += 2;
#endif
         *s++ = h[(n64 >> 60) & 15];
         n64 <<= 4;
         if (pr || (fl & STBSP__LEADING_0X))
         {
            *s++ = stbsp__period;
         }

         // print the bits
         n = pr;
         if (n > 13)
            n = 13;
         if (pr > (stbsp__int32)n)
            tz = pr - n;
         pr = 0;
         while (n--) {
            *s++ = h[(n64 >> 60) & 15];
            n64 <<= 4;
         }

         stbsp__write_exponent(tail, h[17], dp, 1);
         l = (int)(s - (num + STBSP__DIGIT_SPACE));
         s = num + STBSP__DIGIT_SPACE;
         cs = 1 + (3 << 24);
         goto scopy;

      case 'G': // float
      case 'g': // float
         h = (f[0] == 'G') ? hexu : hex;
         fv = va_arg(va, double);
         if (pr < 0)
         {
            pr = 6;
         }
         else if (pr == 0)
         {
            pr = 1;
         }
         if (stbsp__real_to_str(&sn, &l, num, &dp, fv, -pr))
         {
            fl |= STBSP__NEGATIVE;
         }

         // Choose the notation using the rounded exponent and the requested precision.
         n = pr;
         if (!(fl & STBSP__LEADING_0X))
         {
            while (l > 1 && sn[l - 1] == '0')
            {
               --l;
            }
            pr = (stbsp__int32)l;
         }
         if (dp <= -4 || dp > (stbsp__int32)n)
         {
            --pr;
            goto doexpfromg;
         }
         pr = pr > dp ? pr - dp : 0;
         goto dofloatfromg;

      case 'E': // float
      case 'e': // float
         h = (f[0] == 'E') ? hexu : hex;
         fv = va_arg(va, double);
         if (pr < 0)
         {
            pr = 6;
         }
         if (stbsp__real_to_str(&sn, &l, num, &dp, fv, -1 - pr))
         {
            fl |= STBSP__NEGATIVE;
         }
      doexpfromg:
         stbsp__lead_sign(fl, lead);
         if (dp == STBSP__SPECIAL) {
            goto flt_special;
         }
         if (l - 1 > (stbsp__uint32)pr)
         {
            l = pr + 1;
         }
         tz = pr - (l - 1);
         s = (char *)sn;
         if (pr || (fl & STBSP__LEADING_0X))
         {
            --s;
            s[0] = s[1];
            s[1] = stbsp__period;
            ++l;
         }
         pr = 0;
#ifdef STB_SPRINTF_MSVC_MODE
         stbsp__write_exponent(tail, h[14], dp - 1, 3);
#else
         stbsp__write_exponent(tail, h[14], dp - 1, 2);
#endif
         cs = 1 + (3 << 24); // how many tens
         goto scopy;

      case 'F': // float
      case 'f': // float
         fv = va_arg(va, double);
      doafloat:
         // do kilos
         if (fl & STBSP__METRIC_SUFFIX) {
            double divisor;
            divisor = 1000.0f;
            if (fl & STBSP__METRIC_1024)
               divisor = 1024.0;
            while (fl < 0x4000000) {
               if ((fv < divisor) && (fv > -divisor))
                  break;
               fv /= divisor;
               fl += 0x1000000;
            }
         }
         if (pr < 0)
         {
            pr = 6;
         }
         if (stbsp__real_to_str(&sn, &l, num, &dp, fv, pr))
         {
            fl |= STBSP__NEGATIVE;
         }
      dofloatfromg:
         stbsp__lead_sign(fl, lead);
         if (dp == STBSP__SPECIAL) {
         flt_special:
            fl &= ~STBSP__LEADINGZERO;
            s = (char *)sn + ((f[0] >= 'A' && f[0] <= 'Z') ? l : 0);
            cs = 0;
            pr = 0;
            goto scopy;
         }
         {
            // Keep the fractional digits in place and make room on their left.
            stbsp__uint32 const bPoint = pr || (fl & STBSP__LEADING_0X);
            if (dp > 0)
            {
               n = l < (stbsp__uint32)dp ? l : (stbsp__uint32)dp;
               zero_at = n;
               zero_run = dp - n;
               if (fl & STBSP__TRIPLET_COMMA)
               {
                  bGroupedZeros = 1;
                  zero_at += (dp - 1) / 3 - zero_run / 3;
                  zero_run += zero_run / 3;
               }
               l -= n;
               s = (char *)sn - (zero_at - n) - (l && bPoint);
               if (zero_at != n)
               {
                  stbsp__group_digits(s, sn, n, (stbsp__uint32)dp);
               }
               else if (s != sn)
               {
                  stbsp__uint32 j;
                  STBSP__NO_UNROLL_LOOP_START
                  for (j = 0; j < n; ++j)
                  {
                     s[j] = sn[j];
                  }
               }
            }
            else
            {
               s = (char *)sn - 1 - bPoint;
               s[0] = '0';
               zero_at = 1;
            }
            cs = zero_at + zero_run + (3 << 24);
            if (bPoint)
            {
               s[zero_at] = stbsp__period;
            }
            n = zero_at + bPoint;
            if (dp < 0)
            {
               zero_at = n;
               zero_run = -dp < pr ? -dp : pr;
               pr -= (stbsp__int32)zero_run;
            }
            if (l > (stbsp__uint32)pr)
            {
               l = pr;
            }
            tz = pr - (stbsp__int32)l;
            pr = 0;
            l += n + zero_run;
         }

         // handle k,m,g,t
         if (fl & STBSP__METRIC_SUFFIX) {
            char idx;
            idx = 1;
            if (fl & STBSP__METRIC_NOSPACE)
               idx = 0;
            tail[0] = idx;
            tail[1] = ' ';
            {
               if (fl >> 24) { // SI kilo is 'k', JEDEC and SI kibits are 'K'.
                  if (fl & STBSP__METRIC_1024)
                     tail[idx + 1] = "_KMGT"[fl >> 24];
                  else
                     tail[idx + 1] = "_kMGT"[fl >> 24];
                  idx++;
                  // If printing kibits and not in jedec, add the 'i'.
                  if (fl & STBSP__METRIC_1024 && !(fl & STBSP__METRIC_JEDEC)) {
                     tail[idx + 1] = 'i';
                     idx++;
                  }
                  tail[0] = idx;
               }
            }
         };

         goto scopy;
#endif

      case 'B': // upper binary
      case 'b': // lower binary
         h = (f[0] == 'B') ? hexu : hex;
         if (fl & STBSP__LEADING_0X) {
            lead[0] = 2;
            lead[1] = '0';
            lead[2] = h[0xb];
         }
         l = (8 << 4) | (1 << 8);
         goto radixnum;

      case 'o': // octal
         h = hexu;
         if (fl & STBSP__LEADING_0X) {
            lead[0] = 1;
            lead[1] = '0';
         }
         l = (3 << 4) | (3 << 8);
         goto radixnum;

      case 'p': // pointer
         pr = sizeof(void *) * 2;
         fl &= ~STBSP__LEADINGZERO; // 'p' only prints the pointer with zeros
                                    // fall through - to X

      case 'X': // upper hex
      case 'x': // lower hex
         h = (f[0] == 'X') ? hexu : hex;
         l = (4 << 4) | (4 << 8);
         if (fl & STBSP__LEADING_0X) {
            lead[0] = 2;
            lead[1] = '0';
            lead[2] = h[16];
         }
      radixnum:
         fl &= ~(pr >= 0 ? STBSP__LEADINGZERO : 0);
         // get the number
         if (f[0] == 'p')
         {
            n64 = (stbsp__uintptr)va_arg(va, void *);
         }
         else if (fl & STBSP__INTMAX)
         {
            n64 = va_arg(va, stbsp__uint64);
         }
         else if (fl & STBSP__HALFWIDTH)
         {
            n64 = (stbsp__uint32)stbsp__narrow_int(va_arg(va, int), length, 0);
         }
         else
         {
            n64 = va_arg(va, stbsp__uint32);
         }

         s = num + STBSP__NUMSZ;
         // Zero has no prefix, except for the digit required by %#.0o.
         if (n64 == 0) {
            pr = (f[0] == 'o' && lead[0] && pr == 0) ? 1 : pr;
            lead[0] = 0;
            if (pr == 0) {
               l = 0;
               cs = 0;
               goto scopy;
            }
         }
         // convert to string
         for (;;) {
            *--s = h[n64 & ((1 << (l >> 8)) - 1)];
            n64 >>= (l >> 8);
            if (n64 == 0)
            {
               break;
            }
            if (fl & STBSP__TRIPLET_COMMA) {
               ++l;
               if ((l & 15) == ((l >> 4) & 15)) {
                  l &= ~15;
                  *--s = stbsp__comma;
               }
            }
         };
         // get the tens and the comma pos
         cs = (stbsp__uint32)((num + STBSP__NUMSZ) - s) + ((((l >> 4) & 15)) << 24);
         // get the length that we copied
         l = (stbsp__uint32)((num + STBSP__NUMSZ) - s);
         pr -= (f[0] == 'o' && pr > 0) ? lead[0] : 0;
         // copy it
         goto scopy;

      case 'u': // unsigned
         fl &= ~(STBSP__LEADINGPLUS | STBSP__LEADINGSPACE);
         // fall through
      case 'i':
      case 'd': // integer
         // Use unsigned subtraction so the magnitude of the signed minimum fits.
         if (fl & STBSP__INTMAX) {
            stbsp__int64 i64 = va_arg(va, stbsp__int64);
            n64 = (stbsp__uint64)i64;
            if ((f[0] != 'u') && (i64 < 0)) {
               n64 = 0ULL - (stbsp__uint64)i64;
               fl |= STBSP__NEGATIVE;
            }
         } else {
            stbsp__int32 i = va_arg(va, stbsp__int32);
            if (fl & STBSP__HALFWIDTH)
            {
               i = stbsp__narrow_int(i, length, f[0] != 'u');
            }
            n64 = (stbsp__uint32)i;
            if ((f[0] != 'u') && (i < 0)) {
               n64 = 0u - (stbsp__uint32)i;
               fl |= STBSP__NEGATIVE;
            }
         }

#ifndef STB_SPRINTF_NOFLOAT
         if (fl & STBSP__METRIC_SUFFIX) {
            if (n64 < 1024)
               pr = 0;
            else if (pr == -1)
               pr = 1;
            // A metric integer uses the float formatter but has no alternate form.
            fl &= ~STBSP__LEADING_0X;
            fv = (double)(stbsp__int64)n64;
            goto doafloat;
         }
#endif

         s = stbsp__write_decimal(num + STBSP__NUMSZ, n64);
         l = (stbsp__uint32)((num + STBSP__NUMSZ) - s);
         if ((fl & STBSP__TRIPLET_COMMA) && l > 3)
         {
            // The grouped field at the front fits before the 20 digits at the end.
            l = (stbsp__uint32)(stbsp__group_digits(num, s, l, l) - num);
            s = num;
         }
         stbsp__lead_sign(fl, lead);
         fl &= ~(pr >= 0 ? STBSP__LEADINGZERO : 0);
         l = (pr == 0 && l == 1 && s[0] == '0') ? 0 : l;
         cs = l + (3 << 24);
         if (pr < 0)
         {
            pr = 0;
         }

      scopy:
         if ((fw | pr | lead[0]) == 0)
         {
            goto copy_value;
         }
         // Width covers the entire field. Integer precision covers digits only.
         if (pr < (stbsp__int32)l)
         {
            pr = l;
         }
         n = (stbsp__uint32)pr + lead[0] + tail[0] + tz;
         fw = fw > (stbsp__int32)n ? fw - n : 0;
         pr -= l;

         if (!(fl & STBSP__LEFTJUST))
         {
            if (fl & STBSP__LEADINGZERO)
            {
               pr = fw > pr ? fw : pr;
               fw = 0;
            }
            else
            {
               while (fw > 0)
               {
                  stbsp__int32 i;
                  stbsp__cb_buf_clamp(i, fw);
                  fw -= i;
                  bf = stbsp__fill_chars(bf, ' ', i);
                  stbsp__chk_cb_buf(1);
               }
            }
         }

         sn = lead + 1;
         while (lead[0])
         {
            stbsp__int32 i;
            stbsp__cb_buf_clamp(i, lead[0]);
            lead[0] -= (char)i;
            stbsp__copy_tail(bf, sn, i);
            bf += i;
            sn += i;
            stbsp__chk_cb_buf(1);
         }

         if (pr > 0)
         {
            stbsp__int32 i;
            stbsp__uint32 c;

            // copy leading zeros
            c = cs >> 24;
            cs &= 0xffffff;
            if (fl & STBSP__TRIPLET_COMMA)
            {
               // Count digits to the first separator. A separator at the left edge is a zero.
               cs = (pr + cs) % (c + 1);
               if (cs == 0)
               {
                  cs = c + 1;
               }
            }
            do
            {
               stbsp__cb_buf_clamp(i, pr);
               pr -= i;
               if ((fl & STBSP__TRIPLET_COMMA) == 0)
               {
                  bf = stbsp__fill_chars(bf, '0', i);
               }
               else if (c == 3 && i >= 4)
               {
                  if (cs == 4)
                  {
                     *bf++ = '0';
                     --cs;
                     --i;
                  }
                  bf = stbsp__fill_zero_groups(bf, cs, i);
                  cs = (cs - i) & 3;
               }
               else
               {
                  while (i)
                  {
                     if (cs == 0)
                     {
                        cs = c;
                        *bf++ = stbsp__comma;
                     }
                     else
                     {
                        --cs;
                        *bf++ = '0';
                     }
                     --i;
                  }
               }
               stbsp__chk_cb_buf(1);
            } while (pr > 0);
         }

      copy_value:
         // Only the last segment of the string may flush with one byte left.
         n = l;
#ifndef STB_SPRINTF_NOFLOAT
         if (zero_run)
         {
            n = zero_at;
         }
      copy_segment:
#endif
         while (n)
         {
            stbsp__int32 i;
            stbsp__cb_buf_clamp(i, n);
            n -= i;
            bf = stbsp__copy_bytes(bf, s, i);
            s += i;
            stbsp__chk_cb_buf(zero_run == 0);
         }

#ifndef STB_SPRINTF_NOFLOAT
         if (zero_run)
         {
            n = l - zero_at - zero_run;
            while (zero_run)
            {
               stbsp__int32 i;
               stbsp__cb_buf_clamp(i, zero_run);
               if (bGroupedZeros)
               {
                  // Count from the decimal point to resume a group split across callbacks.
                  bf = stbsp__fill_zero_groups(bf, zero_run & 3, i);
               }
               else
               {
                  bf = stbsp__fill_chars(bf, '0', i);
               }
               zero_run -= i;
               stbsp__chk_cb_buf(n == 0);
            }
            goto copy_segment;
         }

         while (tz)
         {
            stbsp__int32 i;
            stbsp__cb_buf_clamp(i, tz);
            tz -= i;
            bf = stbsp__fill_chars(bf, '0', i);
            stbsp__chk_cb_buf(1);
         }

         // copy tail if there is one
         sn = tail + 1;
         while (tail[0])
         {
            stbsp__int32 i;
            stbsp__cb_buf_clamp(i, tail[0]);
            tail[0] -= (char)i;
            stbsp__copy_tail(bf, sn, i);
            bf += i;
            sn += i;
            stbsp__chk_cb_buf(1);
         }

#endif

         if (fl & STBSP__LEFTJUST)
         {
            while (fw > 0)
            {
               stbsp__int32 i;
               stbsp__cb_buf_clamp(i, fw);
               fw -= i;
               bf = stbsp__fill_chars(bf, ' ', i);
               stbsp__chk_cb_buf(1);
            }
         }
         break;

      case 0:
         goto endfmt;
      default: // Unrecognized conversions, including %%.
         fw = 0;
         num[0] = f[0];
         s = num;
         l = 1;
         goto text;
      }
      ++f;
   }
endfmt:

   if (callback)
   {
      stbsp__chk_cb_buf(STB_SPRINTF_MIN - 1);
   }
   else
   {
      *bf = 0;
   }
done:
   if (bf != buf)
   {
      tlen += (size_t)(bf - buf);
   }
   return tlen > INT_MAX ? -1 : (int)tlen;
}

// cleanup
#undef STBSP__LEFTJUST
#undef STBSP__LEADINGPLUS
#undef STBSP__LEADINGSPACE
#undef STBSP__LEADING_0X
#undef STBSP__LEADINGZERO
#undef STBSP__INTMAX
#undef STBSP__HALFWIDTH
#undef STBSP__TRIPLET_COMMA
#undef STBSP__NEGATIVE
#undef STBSP__METRIC_SUFFIX
#undef STBSP__METRIC_1024
#undef STBSP__METRIC_JEDEC
#undef STBSP__METRIC_NOSPACE
#undef STBSP__INLINE
#undef STBSP__NOINLINE
#undef STBSP__NUMSZ
#undef STBSP__NO_UNROLL_LOOP_START
#undef stbsp__chk_cb_buf
#undef stbsp__cb_buf_clamp

// ============================================================================
//   wrapper functions

STBSP__PUBLICDEF int STB_SPRINTF_DECORATE(sprintf)(char * STBSP__RESTRICT buf, char const * STBSP__RESTRICT fmt, ...)
{
   int result;
   va_list va;
   va_start(va, fmt);
   result = STB_SPRINTF_DECORATE(vsprintfcb)(0, 0, buf, fmt, va);
   va_end(va);
   return result;
}

typedef struct stbsp__context
{
   char *buf;
   size_t remaining;
   char tmp[STB_SPRINTF_MIN];
} stbsp__context;

static char *stbsp__clamp_buffer(stbsp__context *c)
{
   // A chunk can borrow the NUL slot, but a count-only call has no storage.
   size_t const required = STB_SPRINTF_MIN > 1 ? STB_SPRINTF_MIN - 1 : 1;
   return c->remaining >= required ? c->buf : c->tmp;
}

static char *stbsp__clamp_callback(const char *buf, void *user, int len)
{
   stbsp__context *c = (stbsp__context *)user;
   size_t const copied = (size_t)len < c->remaining ? (size_t)len : c->remaining;
   if (copied)
   {
      char *const dest = c->buf;
      if (buf != dest)
      {
         stbsp__copy_bytes(dest, buf, (stbsp__uint32)copied);
      }
      c->buf = dest + copied;
      c->remaining -= copied;
   }
   return stbsp__clamp_buffer(c);
}

STBSP__PUBLICDEF int STB_SPRINTF_DECORATE(vsnprintf)(char * STBSP__RESTRICT buf, size_t count, char const * STBSP__RESTRICT fmt, va_list va)
{
   stbsp__context c;
   int result;

   c.buf = buf;
   c.remaining = count ? count - 1 : 0;
   result = STB_SPRINTF_DECORATE(vsprintfcb)(stbsp__clamp_callback, &c, stbsp__clamp_buffer(&c), fmt, va);
   if (count)
   {
      *c.buf = 0;
   }
   return result;
}

STBSP__PUBLICDEF int STB_SPRINTF_DECORATE(snprintf)(char * STBSP__RESTRICT buf, size_t count, char const * STBSP__RESTRICT fmt, ...)
{
   int result;
   va_list va;
   va_start(va, fmt);

   result = STB_SPRINTF_DECORATE(vsnprintf)(buf, count, fmt, va);
   va_end(va);

   return result;
}

STBSP__PUBLICDEF int STB_SPRINTF_DECORATE(vsprintf)(char * STBSP__RESTRICT buf, char const * STBSP__RESTRICT fmt, va_list va)
{
   return STB_SPRINTF_DECORATE(vsprintfcb)(0, 0, buf, fmt, va);
}

// =======================================================================
//   low level float utility functions

#ifndef STB_SPRINTF_NOFLOAT

static stbsp__int32 stbsp__real_to_parts(stbsp__uint64 *OutFraction, int *OutExponent, double value)
{
   stbsp__uint64 bits;
   stbsp__copy8(&bits, &value);
   *OutFraction = bits & ((1ULL << 52) - 1);
   *OutExponent = (int)((bits >> 52) & 2047) - 1023;
   return (int)(bits >> 63);
}

// Unrounded scaling: https://research.swtch.com/fp (Russ Cox).
static stbsp__uint64 const stbsp__powten[] =
{
   1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000,
   10000000000ULL, 100000000000ULL, 1000000000000ULL, 10000000000000ULL,
   100000000000000ULL, 1000000000000000ULL, 10000000000000000ULL,
   100000000000000000ULL, 1000000000000000000ULL, 10000000000000000000ULL
};

// Normalize 10^p to [2^127, 2^128). Each row stores the high and low words
// of the nearest integer at p = 19*k, plus corrections for offsets r = 0..18.
// Bit 63 records rounding down. At bit 3*r, two bits correct the high word
// independently of the low product; the third corrects the low word after
// adding the rounding bit. The reconstructed multiplier rounds up.
static stbsp__uint64 const stbsp__powers[][3] =
{
   { 0x818995ce7aa0e1b2ULL, 0x7343efebd1940994ULL, 0x016c36896d361208ULL }, // 10^-323
   { 0x8c71dcd9ba0b4925ULL, 0x9ff0c08b7f1d0b15ULL, 0x0049249229b69948ULL }, // 10^-304
   { 0x9845418c345644d6ULL, 0x830a13896b78aaaaULL, 0x010d265201840248ULL }, // 10^-285
   { 0xa5178fff668ae0b6ULL, 0x626e974dbe39a873ULL, 0x012cb65b2d92cb20ULL }, // 10^-266
   { 0xb2fe3f0b8599ef07ULL, 0x861fa7e6dcb4aa15ULL, 0x8001001001000208ULL }, // 10^-247
   { 0xc21094364dfb5636ULL, 0x985915fc12f542e5ULL, 0x0125b00b0db65b08ULL }, // 10^-228
   { 0xd267caa862a12d66ULL, 0xd072df63c324fd7cULL, 0x016db2cb4cb6db68ULL }, // 10^-209
   { 0xe41f3d6a7377eecaULL, 0x20caba5f1d9e4a94ULL, 0x0124824924904920ULL }, // 10^-190
   { 0xf7549530e188c128ULL, 0xd12bee59e68ef47dULL, 0x012d92db6d96d120ULL }, // 10^-171
   { 0x8613fd0145877585ULL, 0xbd06742ce95f5f37ULL, 0x006d241a5104db68ULL }, // 10^-152
   { 0x915e2486ef32cd60ULL, 0x0ace1474dc1d122fULL, 0x0024b24924924920ULL }, // 10^-133
   { 0x9d9ba7832936edc0ULL, 0xd54b944b84aa4c0eULL, 0x016cb6db6a269b68ULL }, // 10^-114
   { 0xaae103b5fcd2a881ULL, 0xd652bdc29f26a11aULL, 0x0111944b6d249248ULL }, // 10^-95
   { 0xb94470938fa89bceULL, 0xf808e40e8d5b3e6aULL, 0x0165b6db6d36eb68ULL }, // 10^-76
   { 0xc8de047564d20a8bULL, 0xf245825a5a445275ULL, 0x806d24d86ca65248ULL }, // 10^-57
   { 0xd9c7dced53c72255ULL, 0x96e7bd358c904a21ULL, 0x810120804c140000ULL }, // 10^-38
   { 0xec1e4a7db69561a5ULL, 0x2b31e9e3d06c32e5ULL, 0x8000040000041040ULL }, // 10^-19
   { 0x8000000000000000ULL, 0x0000000000000000ULL, 0x0000000000000000ULL }, // 10^0
   { 0x8ac7230489e80000ULL, 0x0000000000000000ULL, 0x0000000000000000ULL }, // 10^19
   { 0x96769950b50d88f4ULL, 0x1314448000000000ULL, 0x0100000000000000ULL }, // 10^38
   { 0xa321f2d7226895c7ULL, 0xaff72d52192b6a0dULL, 0x800914924d24d288ULL }, // 10^57
   { 0xb0de65388cc8ada8ULL, 0x3b25a55f43294bccULL, 0x012586c924804100ULL }, // 10^76
   { 0xbfc2ef456ae276e8ULL, 0x9e3fedd8c321a67fULL, 0x016d94496db68220ULL }, // 10^95
   { 0xcfe87f7cef46ff16ULL, 0xe612641865679a64ULL, 0x016932d96d269a28ULL }, // 10^114
   { 0xe16a1dc9d8545e94ULL, 0xf4296dd6fef3d67bULL, 0x0005b01b49a6d268ULL }, // 10^133
   { 0xf46518c2ef5b8cd1ULL, 0x7eb258665fc25d69ULL, 0x804830d345000000ULL }, // 10^152
   { 0x847c9b5d7c2e09b7ULL, 0x69956135febada11ULL, 0x8069a65369b4db48ULL }, // 10^171
   { 0x8fa475791a569d10ULL, 0xf96e017d694487bdULL, 0x01b6dacb61375b68ULL }, // 10^190
   { 0x9bbcc7a142b17ccbULL, 0x88a66076400bb692ULL, 0x014912936d309848ULL }, // 10^209
   { 0xa8d9d1535ce3b396ULL, 0x7f1839a741a14d0dULL, 0x8048b2ca05021808ULL }, // 10^228
   { 0xb7118682dbb66a77ULL, 0x3fbc8c33221dc2a2ULL, 0x010112c92492c968ULL }, // 10^247
   { 0xc67bb4597ce2ce48ULL, 0xb143c6053edcd0d5ULL, 0x8061208a48041000ULL }, // 10^266
   { 0xd732290fbacaf133ULL, 0xa97c177947ad4095ULL, 0x800d925a48844248ULL }, // 10^285
   { 0xe950df20247c83fdULL, 0x47c6b82ef32a2069ULL, 0x816494002c108000ULL }, // 10^304
   { 0xfcf62c1dee382c42ULL, 0x46729e03dd9ed7b5ULL, 0x800000c800100800ULL }, // 10^323
};

static stbsp__uint64 stbsp__mul128(stbsp__uint64 a, stbsp__uint64 b, stbsp__uint64 *OutHigh)
{
#if defined(__SIZEOF_INT128__)
   __uint128_t const product = (__uint128_t)a * b;
   *OutHigh = (stbsp__uint64)(product >> 64);
   return (stbsp__uint64)product;
#elif defined(_MSC_VER) && (defined(_M_ARM64) || defined(_M_ARM64EC))
   *OutHigh = __umulh(a, b);
   return a * b;
#elif defined(_MSC_VER) && defined(_M_X64)
   return _umul128(a, b, OutHigh);
#else
   stbsp__uint64 const ll = (stbsp__uint64)(stbsp__uint32)a * (stbsp__uint32)b;
   stbsp__uint64 const lh = (stbsp__uint32)a * (b >> 32);
   stbsp__uint64 const hl = (a >> 32) * (stbsp__uint32)b;
   stbsp__uint64 const hh = (a >> 32) * (b >> 32);
   stbsp__uint64 const middle = (ll >> 32) + (stbsp__uint32)lh + (stbsp__uint32)hl;
   *OutHigh = hh + (lh >> 32) + (hl >> 32) + (middle >> 32);
   return (middle << 32) | (stbsp__uint32)ll;
#endif
}

// Both fixed-point logarithms give exact floors over the binary64 exponent range.
static int stbsp__floor_q20(int value)
{
   return (int)(((stbsp__uint32)value ^ 0x80000000u) >> 20) - 2048;
}

static int stbsp__log2_pow10(int power)
{
   return stbsp__floor_q20(3483294 * power);
}

// With 10^power = N * 2^(binade+1), 1/2 <= N < 1, project x*N onto a
// 64-bit grid. Preserve which side of each half-step it lies on, including ties.
static stbsp__uint64 stbsp__scale_decimal(stbsp__uint64 x, int power, int binade, stbsp__uint64 half)
{
   stbsp__uint64 high, middle;
   if ((unsigned)power <= 19)
   {
      stbsp__uint64 const exact = stbsp__powten[power] << (63 - binade);
      middle = stbsp__mul128(x, exact, &high);
      return high | (middle != 0);
   }
   else
   {
      // Powers -307..341 fit in 35 blocks. Doubling 10^r keeps shift in [1,61].
      unsigned short const index = (unsigned short)(power + 323);
      stbsp__uint64 const *block = stbsp__powers[index / 19];
      int const r = index % 19;
      int const shift = 1 + binade - stbsp__log2_pow10(power - r);
      stbsp__uint64 const scale = stbsp__powten[r] << 1;
      stbsp__uint64 const correction = block[2] >> (3 * r);
      stbsp__uint64 top;
      stbsp__uint64 const rem = stbsp__mul128(block[0], scale, &top);
      stbsp__uint64 const factor = ((top << (64 - shift)) | (rem >> shift)) + (correction & 3);
      stbsp__uint64 const mask = half - 1;
      middle = stbsp__mul128(x, factor, &high);

      // The low word can advance high by at most one. Only a half-step or
      // the position immediately below it needs the rest of the product.
      if ((high & mask) == 0 || (high & mask) == mask)
      {
         stbsp__uint64 bottom, add;
         stbsp__uint64 const tail = stbsp__mul128(block[1], scale, &bottom);
         stbsp__uint64 const lower = (bottom << (64 - shift)) | (tail >> shift);
         stbsp__uint64 const adjustment = (block[2] >> 63) + ((correction >> 2) & 1);
         stbsp__uint64 const low = (rem << (64 - shift)) + lower + adjustment;
         stbsp__mul128(x, low, &add);
         middle += add;
         high += (middle < add);
         // At an exact tie the multiplier's rounding error fits below middle.
         high |= (middle != 0);
      }
      return high;
   }
}

static stbsp__int32 stbsp__real_to_str(char const **OutStart, stbsp__uint32 *OutLen, char *Out, int *OutDecimalPos, double value, int precision)
{
   stbsp__uint64 x, half, scaled, whole, distance;
   int exponent, power, binade, shift;
   int const bNegative = stbsp__real_to_parts(&x, &exponent, value);
   int const digits = precision < 0 && precision > -18 ? -precision : 18;
   char *const end = Out + STBSP__DIGIT_SPACE;
   if (exponent == 1024)
   {
      *OutStart = x ? "nanNAN" : "infINF";
      *OutDecimalPos = STBSP__SPECIAL;
      *OutLen = 3;
      return bNegative;
   }

   // Normalize the magnitude to x * 2^(exponent-63), including subnormals.
   x <<= 11;
   if (exponent == -1023)
   {
      if (!x)
      {
         goto zero;
      }
      exponent = -1022;
      while (!(x >> 63))
      {
         x <<= 1;
         --exponent;
      }
   }
   else
   {
      x |= 1ULL << 63;
   }

   // The leading binary bit gives a lower bound on the decimal decade.
   // For %f, stop at the requested place even if that leaves no whole digits.
   power = digits - 1 - stbsp__floor_q20(315653 * exponent);
   if (precision >= 0 && precision < power)
   {
      power = precision;
   }
   binade = stbsp__log2_pow10(power);
   shift = 61 - exponent - binade;
   if (shift > 63)
   {
      goto zero;
   }

   // One unit of value * 10^power spans two half-steps. Shift in two
   // stages because the unit itself can be 2^64 for small fixed values.
   half = 1ULL << shift;
   scaled = stbsp__scale_decimal(x, power, binade, half);
   whole = (scaled >> shift) >> 1;
   if (whole >= stbsp__powten[digits])
   {
      // Crossing a decade requires rounding the original position to tens.
      // Rounding twice would turn 14.75 into 20 at one significant digit.
      whole /= 10;
      half *= 10;
      --power;
   }
   distance = scaled - 2 * (whole * half);
   if (distance > half || (distance == half && (whole & 1)))
   {
      ++whole;
   }
   if (!whole)
   {
      goto zero;
   }

   *OutStart = stbsp__write_decimal(end, whole);
   *OutLen = (stbsp__uint32)(end - *OutStart);
   *OutDecimalPos = (int)*OutLen - power;
   return bNegative;

zero:
   end[-1] = '0';
   *OutStart = end - 1;
   *OutLen = 1;
   *OutDecimalPos = 1;
   return bNegative;
}

#undef STBSP__SPECIAL
#undef STBSP__DIGIT_SPACE

#endif // STB_SPRINTF_NOFLOAT

// clean up
#undef STBSP__WORD_BYTES
#undef stbsp__copy8
#undef stbsp__copy_fixed
#undef stbsp__uint32
#undef stbsp__int32
#undef stbsp__uint64
#undef stbsp__int64
#undef STBSP__BYTE_SCAN

#endif // STB_SPRINTF_IMPLEMENTATION

/*
------------------------------------------------------------------------------
This software is available under 2 licenses -- choose whichever you prefer.
------------------------------------------------------------------------------
ALTERNATIVE A - MIT License
Copyright (c) 2017 Sean Barrett
Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this
software, either in source code form or as a compiled binary, for any purpose,
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this
software dedicate any and all copyright interest in the software to the public
domain. We make this dedication for the benefit of the public at large and to
the detriment of our heirs and successors. We intend this dedication to be an
overt act of relinquishment in perpetuity of all present and future rights to
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
------------------------------------------------------------------------------
*/
