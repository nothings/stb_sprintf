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

It only uses va_args macros from the C runtime to do it's work. It
does cast doubles to S64s and shifts and divides U64s, which does
drag in CRT code on most platforms.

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
This code uses a internal float->ascii conversion method that uses
doubles with error correction (double-doubles, for ~105 bits of
precision).  This conversion is round-trip perfect - that is, an atof
of the values output here will give you the bit-exact double back.

One difference is that our insignificant digits will be different than
with MSVC or GCC (but they don't match each other either).  We also
don't attempt to find the minimum length matching float (pre-MSVC15
doesn't either).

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
#define stbsp__copy_word stbsp__copy8
#else
#define STBSP__WORD_BYTES 4
#define stbsp__copy_word stbsp__copy4
#endif

#ifndef STB_SPRINTF_MSVC_MODE // used for MSVC2013 and earlier (MSVC2015 matches GCC)
#if defined(_MSC_VER) && (_MSC_VER < 1900)
#define STB_SPRINTF_MSVC_MODE
#endif
#endif

#ifndef STB_SPRINTF_NOFLOAT
// The converter writes up to 20 digits backwards in eight-digit chunks.
// The rest of num holds the digits with separators and a decimal point.
#define STBSP__DIGIT_SPACE 32
static stbsp__int32 stbsp__real_to_str(char const **start, stbsp__uint32 *len, char *out, stbsp__int32 *decimal_pos, double value, stbsp__uint32 frac_digits);
static stbsp__int32 stbsp__real_to_parts(stbsp__int64 *bits, stbsp__int32 *expo, double value);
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
#define STBSP__METRIC_SUFFIX 256
#define STBSP__HALFWIDTH 512
#define STBSP__METRIC_NOSPACE 1024
#define STBSP__METRIC_1024 2048
#define STBSP__METRIC_JEDEC 4096

// Both char and short arrive through the default argument promotions as int.
static int stbsp__narrow_int(int value, char const *length, int bSigned)
{
   if (length[1] == 'h')
   {
      return bSigned ? (signed char)value : (unsigned char)value;
   }
   return bSigned ? (short)value : (unsigned short)value;
}

static void stbsp__lead_sign(stbsp__uint32 fl, char *sign)
{
   sign[0] = 0;
   if (fl & STBSP__NEGATIVE) {
      sign[0] = 1;
      sign[1] = '-';
   } else if (fl & STBSP__LEADINGSPACE) {
      sign[0] = 1;
      sign[1] = ' ';
   } else if (fl & STBSP__LEADINGPLUS) {
      sign[0] = 1;
      sign[1] = '+';
   }
}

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
#define stbsp__copy2(Out, Src) __builtin_memcpy((Out), (Src), 2)
#define stbsp__copy4(Out, Src) __builtin_memcpy((Out), (Src), 4)
#define stbsp__copy8(Out, Src) __builtin_memcpy((Out), (Src), 8)
#elif defined(_MSC_VER)
#include <string.h>
#pragma intrinsic(memcpy)
#define stbsp__copy2(Out, Src) memcpy((Out), (Src), 2)
#define stbsp__copy4(Out, Src) memcpy((Out), (Src), 4)
#define stbsp__copy8(Out, Src) memcpy((Out), (Src), 8)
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
#if defined(stbsp__copy2) && !defined(STB_SPRINTF_NOUNALIGNED)
   stbsp__copy2(Out, digits + pair * 2);
#else
   Out[0] = digits[pair * 2];
   Out[1] = digits[pair * 2 + 1];
#endif
}

#ifndef STBSP__BYTE_SCAN
static int stbsp__is_literal_aligned(char const *src, char const *dest, stbsp__uint32 width)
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

static int stbsp__has_zero32(stbsp__uint32 value)
{
   return ((value - 0x01010101u) & ~value & 0x80808080u) != 0;
}

#if STBSP__WORD_BYTES == 8
static stbsp__uint64 stbsp__read64(char const *src)
{
   stbsp__uint64 value;
   stbsp__copy8(&value, src);
   return value;
}

static int stbsp__has_zero64(stbsp__uint64 value)
{
   return ((value - 0x0101010101010101ULL) & ~value & 0x8080808080808080ULL) != 0;
}
#endif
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

// The byte tails, prefixes and suffixes are at most seven bytes. Let the word loops vectorize.
#if defined(_MSC_VER) && !defined(__clang__) && _MSC_VER >= 1900
#define STBSP__NO_UNROLL_LOOP_START __pragma(loop(no_vector))
#elif defined(__clang__) && (__clang_major__ >= 4 || (__clang_major__ == 3 && __clang_minor__ >= 5))
#define STBSP__NO_UNROLL_LOOP_START _Pragma("clang loop unroll(disable)") _Pragma("clang loop vectorize(disable)")
#elif defined(__GNUC__) && __GNUC__ >= 14
#define STBSP__NO_UNROLL_LOOP_START _Pragma("GCC unroll 0") _Pragma("GCC novector")
#else
#define STBSP__NO_UNROLL_LOOP_START
#endif

static char *stbsp__copy_bytes(char *Out, char const *src, stbsp__uint32 count)
{
#ifndef STB_SPRINTF_NOUNALIGNED
   // Mask the original count so Clang can see the bound on the byte loop.
   stbsp__uint32 const tail = count & (STBSP__WORD_BYTES - 1);
   while (count >= STBSP__WORD_BYTES)
   {
      stbsp__copy_word(Out, src);
      Out += STBSP__WORD_BYTES;
      src += STBSP__WORD_BYTES;
      count -= STBSP__WORD_BYTES;
   }
   count = tail;
   STBSP__NO_UNROLL_LOOP_START
#endif
   while (count)
   {
      *Out++ = *src++;
      --count;
   }
   return Out;
}

static char *stbsp__copy_field(char *Out, char const *src, stbsp__uint32 count)
{
#if STBSP__WORD_BYTES == 8 && !defined(STB_SPRINTF_NOUNALIGNED)
   if (count >= 4 && count < 8)
   {
      // Overlap the first and last four bytes to stay inside the field without a byte loop.
      stbsp__copy4(Out, src);
      stbsp__copy4(Out + count - 4, src + count - 4);
      return Out + count;
   }
#endif
   return stbsp__copy_bytes(Out, src, count);
}

#if defined(__clang__)
// Keep the pattern variable so Clang doesn't turn short fills into memset calls.
__attribute__((__noinline__))
#endif
static char *stbsp__fill_pattern(char *Out, stbsp__uint32 pattern, stbsp__uint32 count)
{
   char *const end = Out + count;
   stbsp__uint32 tail = count & (STBSP__WORD_BYTES - 1);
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
   // Count down so MSVC emits byte stores instead of calling memcpy.
   STBSP__NO_UNROLL_LOOP_START
   while (tail)
   {
      --tail;
      Out[tail] = bytes[tail];
   }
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

#undef stbsp__copy2
#undef stbsp__copy4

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

#if STBSP__WORD_BYTES == 8
   if ((stbsp__uintptr)sn & 4)
   {
      if (limit < 4 || stbsp__has_zero32(stbsp__read32(sn)))
      {
         goto scan_bytes;
      }
      sn += 4;
      limit -= 4;
   }
   while (limit >= 8 && !stbsp__has_zero64(stbsp__read64(sn)))
   {
      sn += 8;
      limit -= 8;
   }
   if (limit >= 4 && !stbsp__has_zero32(stbsp__read32(sn)))
#else
   while (limit >= 4 && !stbsp__has_zero32(stbsp__read32(sn)))
#endif
   {
      sn += 4;
      limit -= 4;
   }
#if STBSP__WORD_BYTES == 8
scan_bytes:
#endif
#endif

   while (limit && *sn)
   {
      ++sn;
      --limit;
   }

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
      stbsp__uint32 fl;
      char const *length;
      stbsp__uint32 zero_run = 0;
#ifndef STB_SPRINTF_NOFLOAT
      stbsp__uint32 zero_at = 0;
      int bGroupedZeros = 0;
#endif

      // macros for the callback buffer stuff
      #define stbsp__chk_cb_bufL(bytes)                        \
         {                                                     \
            int len = (int)(bf - buf);                         \
            if ((len + (bytes)) >= STB_SPRINTF_MIN) {          \
               tlen += len;                                    \
               if (0 == (bf = buf = callback(buf, user, len))) \
                  goto done;                                   \
            }                                                  \
         }
      #define stbsp__chk_cb_buf(bytes)    \
         {                                \
            if (callback) {               \
               stbsp__chk_cb_bufL(bytes); \
            }                             \
         }
      #define stbsp__flush_cb()                      \
         {                                           \
            stbsp__chk_cb_bufL(STB_SPRINTF_MIN - 1); \
         } // flush if there is even one byte in the buffer
      #define stbsp__cb_buf_clamp(cl, v)                \
         cl = v;                                        \
         if (callback) {                                \
            int lg = STB_SPRINTF_MIN - (int)(bf - buf); \
            if (cl > lg)                                \
               cl = lg;                                 \
         }

      for (;;)
      {
#ifndef STBSP__BYTE_SCAN
         if (f[0] && f[0] != '%' && stbsp__is_literal_aligned(f, bf, 4))
         {
            int available = callback ? STB_SPRINTF_MIN - (int)(bf - buf) : INT_MAX;
            while (available >= 4)
            {
               stbsp__uint32 word, zeros, percents;
#if STBSP__WORD_BYTES == 8
               if (stbsp__is_literal_aligned(f, bf, 8))
               {
                  while (available >= 8)
                  {
                     stbsp__uint64 const pair = stbsp__read64(f);
                     // XOR with '%' leaves every byte's high bit intact, so both tests share one mask.
                     stbsp__uint64 const zero = pair - 0x0101010101010101ULL;
                     stbsp__uint64 const percent = (pair ^ 0x2525252525252525ULL) - 0x0101010101010101ULL;
                     if ((zero | percent) & ~pair & 0x8080808080808080ULL)
                     {
                        break;
                     }
                     stbsp__write64(bf, pair);
                     bf += 8;
                     f += 8;
                     available -= 8;
                  }
                  if (available < 4)
                  {
                     break;
                  }
               }
#endif
               // A four-byte literal can fill a callback chunk exactly; byte copies flush one early.
               word = stbsp__read32(f);
               zeros = word - 0x01010101u;
               percents = (word ^ 0x25252525u) - 0x01010101u;
               if ((zeros | percents) & ~word & 0x80808080u)
               {
                  break;
               }
               stbsp__write32(bf, word);
               bf += 4;
               f += 4;
               available -= 4;
            }
         }
#endif
         if (f[0] == '%')
         {
            break;
         }
         if (f[0] == 0)
         {
            goto endfmt;
         }
         stbsp__chk_cb_buf(1);
         *bf++ = f[0];
         ++f;
      }
      ++f;

      // ok, we have a percent, read the modifiers first
      fw = 0;
      pr = -1;
      fl = 0;
      tz = 0;

      // flags
      for (;;) {
         switch (f[0]) {
         // if we have left justify
         case '-':
            fl |= STBSP__LEFTJUST;
            ++f;
            continue;
         // if we have leading plus
         case '+':
            fl = (fl & ~STBSP__LEADINGSPACE) | STBSP__LEADINGPLUS;
            ++f;
            continue;
         // if we have leading space
         case ' ':
            fl |= (fl & STBSP__LEADINGPLUS) ? 0 : STBSP__LEADINGSPACE;
            ++f;
            continue;
         // if we have leading 0x
         case '#':
            fl |= STBSP__LEADING_0X;
            ++f;
            continue;
         // if we have thousand commas
         case '\'':
            fl |= STBSP__TRIPLET_COMMA;
            ++f;
            continue;
         // if we have kilo marker (none->kilo->kibi->jedec)
         case '$':
            if (fl & STBSP__METRIC_SUFFIX) {
               if (fl & STBSP__METRIC_1024) {
                  fl |= STBSP__METRIC_JEDEC;
               } else {
                  fl |= STBSP__METRIC_1024;
               }
            } else {
               fl |= STBSP__METRIC_SUFFIX;
            }
            ++f;
            continue;
         // if we don't want space between metric suffix and number
         case '_':
            fl |= STBSP__METRIC_NOSPACE;
            ++f;
            continue;
         // if we have leading zero
         case '0':
            fl |= STBSP__LEADINGZERO;
            ++f;
            continue;
         default: goto flags_done;
         }
      }
   flags_done:

      // get the field width
      if (f[0] == '*') {
         fw = va_arg(va, int);
         fl |= (fw < 0) ? STBSP__LEFTJUST : 0;
         fw = (fw < 0 && fw >= -0x7fffffff) ? -fw : fw;
         ++f;
      } else {
         while ((f[0] >= '0') && (f[0] <= '9')) {
            fw = fw * 10 + f[0] - '0';
            f++;
         }
      }
      // get the precision
      if (f[0] == '.') {
         ++f;
         if (f[0] == '*') {
            pr = va_arg(va, int);
            pr = (pr < 0) ? -1 : pr;
            ++f;
         } else {
            pr = 0;
            while ((f[0] >= '0') && (f[0] <= '9')) {
               pr = pr * 10 + f[0] - '0';
               f++;
            }
         }
      }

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
      switch (f[0]) {
         #define STBSP__NUMSZ 72 // 64 binary digits and seven separators
         char num[STBSP__NUMSZ];
         char lead[8];
         char tail[8];
         char *s;
         char const *h;
         stbsp__uint32 l, n, cs;
         stbsp__uint64 n64;
#ifndef STB_SPRINTF_NOFLOAT
         double fv;
#endif
         stbsp__int32 dp;
         char const *sn;

      case 's':
         // get the string
         s = va_arg(va, char *);
         if (s == 0)
            s = (char *)"null";
         // get the length, limited to desired precision
         // always limit to ~0u chars since our counts are 32b
         l = stbsp__strlen_limited(s, (pr >= 0) ? (stbsp__uint32)pr : ~0u);
         lead[0] = 0;
         tail[0] = 0;
         pr = 0;
         dp = 0;
         cs = 0;
         // copy the string in
         goto scopy;

      case 'c': // char
         // get the character
         s = num + STBSP__NUMSZ - 1;
         *s = (char)va_arg(va, int);
         l = 1;
         lead[0] = 0;
         tail[0] = 0;
         pr = 0;
         dp = 0;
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
         lead[0] = 0;
         tail[0] = 0;
         pr = 0;
         cs = 0;
         STBSP__NOTUSED(dp);
         goto scopy;
#else
      case 'A': // hex float
      case 'a': // hex float
         h = (f[0] == 'A') ? hexu : hex;
         fv = va_arg(va, double);
         // read the double into a string
         if (stbsp__real_to_parts((stbsp__int64 *)&n64, &dp, fv))
            fl |= STBSP__NEGATIVE;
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
         sn = s;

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

         // print the expo
         tail[1] = h[17];
         if (dp < 0) {
            tail[2] = '-';
            dp = -dp;
         } else
            tail[2] = '+';
         n = (dp >= 1000) ? 6 : ((dp >= 100) ? 5 : ((dp >= 10) ? 4 : 3));
         tail[0] = (char)n;
         for (;;) {
            tail[n] = '0' + dp % 10;
            if (n <= 3)
               break;
            --n;
            dp /= 10;
         }

         dp = (int)(s - sn);
         l = (int)(s - (num + STBSP__DIGIT_SPACE));
         s = num + STBSP__DIGIT_SPACE;
         cs = 1 + (3 << 24);
         goto scopy;

      case 'G': // float
      case 'g': // float
         h = (f[0] == 'G') ? hexu : hex;
         fv = va_arg(va, double);
         if (pr == -1)
            pr = 6;
         else if (pr == 0)
            pr = 1; // default is 6
         // read the double into a string
         if (stbsp__real_to_str(&sn, &l, num, &dp, fv, (pr - 1) | 0x80000000))
            fl |= STBSP__NEGATIVE;

         // clamp the precision and delete extra zeros after clamp
         n = pr;
         l = (dp != STBSP__SPECIAL && l > n) ? n : l;
         while ((l > 1) && (pr) && (sn[l - 1] == '0')) {
            --pr;
            --l;
         }

         // should we use %e
         if ((dp <= -4) || (dp > (stbsp__int32)n)) {
            if (pr > (stbsp__int32)l)
               pr = l - 1;
            else if (pr)
               --pr; // when using %e, there is one digit before the decimal
            pr = (fl & STBSP__LEADING_0X) ? (stbsp__int32)n - 1 : pr;
            goto doexpfromg;
         }
         // this is the insane action to get the pr to match %g semantics for %f
         if (dp > 0) {
            pr = (dp < (stbsp__int32)l) ? l - dp : 0;
         } else {
            pr = -dp + ((pr > (stbsp__int32)l) ? (stbsp__int32) l : pr);
         }
         pr = (fl & STBSP__LEADING_0X) ? (stbsp__int32)n - dp : pr;
         goto dofloatfromg;

      case 'E': // float
      case 'e': // float
         h = (f[0] == 'E') ? hexu : hex;
         fv = va_arg(va, double);
         if (pr == -1)
            pr = 6; // default is 6
         // read the double into a string
         if (stbsp__real_to_str(&sn, &l, num, &dp, fv, pr | 0x80000000))
            fl |= STBSP__NEGATIVE;
      doexpfromg:
         tail[0] = 0;
         stbsp__lead_sign(fl, lead);
         if (dp == STBSP__SPECIAL) {
            goto flt_special;
         }
         s = num + STBSP__DIGIT_SPACE;
         // handle leading chars
         *s++ = sn[0];

         if (pr || (fl & STBSP__LEADING_0X))
         {
            *s++ = stbsp__period;
         }

         // handle after decimal
         if ((l - 1) > (stbsp__uint32)pr)
            l = pr + 1;
         if (l > 1)
         {
            s = stbsp__copy_bytes(s, sn + 1, l - 1);
         }
         // trailing zeros
         tz = pr - (l - 1);
         pr = 0;
         // dump expo
         tail[1] = h[0xe];
         dp -= 1;
         if (dp < 0) {
            tail[2] = '-';
            dp = -dp;
         } else
            tail[2] = '+';
#ifdef STB_SPRINTF_MSVC_MODE
         n = 5;
#else
         n = (dp >= 100) ? 5 : 4;
#endif
         tail[0] = (char)n;
         for (;;) {
            tail[n] = '0' + dp % 10;
            if (n <= 3)
               break;
            --n;
            dp /= 10;
         }
         cs = 1 + (3 << 24); // how many tens
         goto flt_lead;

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
         if (pr == -1)
            pr = 6; // default is 6
         // read the double into a string
         if (stbsp__real_to_str(&sn, &l, num, &dp, fv, pr))
            fl |= STBSP__NEGATIVE;
      dofloatfromg:
         tail[0] = 0;
         stbsp__lead_sign(fl, lead);
         if (dp == STBSP__SPECIAL) {
         flt_special:
            fl &= ~STBSP__LEADINGZERO;
            s = (char *)sn + ((f[0] >= 'A' && f[0] <= 'Z') ? l : 0);
            cs = 0;
            pr = 0;
            goto scopy;
         }
         s = num + STBSP__DIGIT_SPACE;

         // The exponent can imply hundreds of zeros on one side of the point.
         // Count their output width, including grouping, without storing them.
         if (dp > 0)
         {
            n = l < (stbsp__uint32)dp ? l : (stbsp__uint32)dp;
            if (fl & STBSP__TRIPLET_COMMA)
            {
               stbsp__uint32 digit;
               for (digit = 0; digit < n; ++digit)
               {
                  if (digit && (dp - digit) % 3 == 0)
                  {
                     *s++ = stbsp__comma;
                  }
                  *s++ = sn[digit];
               }
            }
            else
            {
               s = stbsp__copy_bytes(s, sn, n);
            }
            sn += n;
            l -= n;
            zero_at = (stbsp__uint32)(s - (num + STBSP__DIGIT_SPACE));
            zero_run = dp - n;
            if (fl & STBSP__TRIPLET_COMMA)
            {
               bGroupedZeros = 1;
               zero_run += zero_run / 3;
            }
            cs = zero_at + zero_run + (3 << 24);
         }
         else
         {
            *s++ = '0';
            cs = 1 + (3 << 24);
         }
         if (pr || (fl & STBSP__LEADING_0X))
         {
            *s++ = stbsp__period;
         }
         if (dp < 0)
         {
            zero_at = (stbsp__uint32)(s - (num + STBSP__DIGIT_SPACE));
            zero_run = -dp < pr ? -dp : pr;
            pr -= (stbsp__int32)zero_run;
         }
         if (l > (stbsp__uint32)pr)
         {
            l = pr;
         }
         s = stbsp__copy_bytes(s, sn, l);
         tz = pr - (stbsp__int32)l;
         pr = 0;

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

      flt_lead:
         // Field width includes the implied zeros and their separators.
         l = (stbsp__uint32)(s - (num + STBSP__DIGIT_SPACE)) + zero_run;
         s = num + STBSP__DIGIT_SPACE;
         goto scopy;
#endif

      case 'B': // upper binary
      case 'b': // lower binary
         h = (f[0] == 'B') ? hexu : hex;
         lead[0] = 0;
         if (fl & STBSP__LEADING_0X) {
            lead[0] = 2;
            lead[1] = '0';
            lead[2] = h[0xb];
         }
         l = (8 << 4) | (1 << 8);
         goto radixnum;

      case 'o': // octal
         h = hexu;
         lead[0] = 0;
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
         lead[0] = 0;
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
         dp = 0;
         // clear tail, and clear leading if value is zero
         tail[0] = 0;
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

         // convert to string
         s = num + STBSP__NUMSZ;
         l = 0;

         for (;;) {
            // do in 32-bit chunks (avoid lots of 64-bit divides even with constant denominators)
            char *o = s - 8;
            if (n64 >= 100000000) {
               n = (stbsp__uint32)(n64 % 100000000);
               n64 /= 100000000;
            } else {
               n = (stbsp__uint32)n64;
               n64 = 0;
            }
            if ((fl & STBSP__TRIPLET_COMMA) == 0) {
               do {
                  s -= 2;
                  stbsp__write_digit_pair(s, n % 100);
                  n /= 100;
               } while (n);
            }
            while (n) {
               if ((fl & STBSP__TRIPLET_COMMA) && (l++ == 3)) {
                  l = 0;
                  *--s = stbsp__comma;
                  --o;
               } else {
                  *--s = (char)(n % 10) + '0';
                  n /= 10;
               }
            }
            if (n64 == 0) {
               if (s != num + STBSP__NUMSZ && s[0] == '0')
               {
                  ++s;
               }
               break;
            }
            while (s != o)
               if ((fl & STBSP__TRIPLET_COMMA) && (l++ == 3)) {
                  l = 0;
                  *--s = stbsp__comma;
                  --o;
               } else {
                  *--s = '0';
               }
         }

         tail[0] = 0;
         stbsp__lead_sign(fl, lead);

         // get the length that we copied
         l = (stbsp__uint32)((num + STBSP__NUMSZ) - s);
         if (l == 0) {
            *--s = '0';
            l = 1;
         }
         fl &= ~(pr >= 0 ? STBSP__LEADINGZERO : 0);
         l = (pr == 0 && l == 1 && s[0] == '0') ? 0 : l;
         cs = l + (3 << 24);
         if (pr < 0)
            pr = 0;

      scopy:
         // get fw=leading/trailing space, pr=leading zeros
         if (pr < (stbsp__int32)l)
            pr = l;
         n = pr + lead[0] + tail[0] + tz;
         if (fw < (stbsp__int32)n)
            fw = n;
         fw -= n;
         pr -= l;

         // handle right justify and leading zeros
         if ((fl & STBSP__LEFTJUST) == 0) {
            if (fl & STBSP__LEADINGZERO) // if leading zeros, everything is in pr
            {
               pr = (fw > pr) ? fw : pr;
               fw = 0;
            }
         }

         // copy the spaces and/or zeros
         if (fw + pr)
         {
            stbsp__int32 i;
            stbsp__uint32 c;

            if ((fl & STBSP__LEFTJUST) == 0)
            {
               while (fw > 0)
               {
                  stbsp__cb_buf_clamp(i, fw);
                  fw -= i;
                  bf = stbsp__fill_chars(bf, ' ', i);
                  stbsp__chk_cb_buf(1);
               }
            }

            // copy leader
            sn = lead + 1;
            while (lead[0]) {
               stbsp__cb_buf_clamp(i, lead[0]);
               lead[0] -= (char)i;
               STBSP__NO_UNROLL_LOOP_START
               while (i)
               {
                  *bf++ = *sn++;
                  --i;
               }
               stbsp__chk_cb_buf(1);
            }

            if (pr <= 0)
            {
               goto copy_value;
            }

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

         // copy leader if there is still one
         sn = lead + 1;
         while (lead[0]) {
            stbsp__int32 i;
            stbsp__cb_buf_clamp(i, lead[0]);
            lead[0] -= (char)i;
            STBSP__NO_UNROLL_LOOP_START
            while (i)
            {
               *bf++ = *sn++;
               --i;
            }
            stbsp__chk_cb_buf(1);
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
            bf = stbsp__copy_field(bf, s, i);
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
#endif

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
         while (tail[0]) {
            stbsp__int32 i;
            stbsp__cb_buf_clamp(i, tail[0]);
            tail[0] -= (char)i;
            STBSP__NO_UNROLL_LOOP_START
            while (i)
            {
               *bf++ = *sn++;
               --i;
            }
            stbsp__chk_cb_buf(1);
         }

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
      default: // unknown, just copy code
         s = num + STBSP__NUMSZ - 1;
         *s = f[0];
         l = 1;
         fw = fl = 0;
         lead[0] = 0;
         tail[0] = 0;
         pr = 0;
         dp = 0;
         cs = 0;
         goto scopy;
      }
      ++f;
   }
endfmt:

   if (!callback)
      *bf = 0;
   else
      stbsp__flush_cb();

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
#undef STBSP__NUMSZ
#undef STBSP__NO_UNROLL_LOOP_START
#undef stbsp__chk_cb_bufL
#undef stbsp__chk_cb_buf
#undef stbsp__flush_cb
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

// Transfer the double's representation without aliasing it through an integer pointer.
#define STBSP__COPYFP(Out, Src) stbsp__copy8(&(Out), &(Src))

// get float info
static stbsp__int32 stbsp__real_to_parts(stbsp__int64 *bits, stbsp__int32 *expo, double value)
{
   double d;
   stbsp__int64 b = 0;

   // load value and round at the frac_digits
   d = value;

   STBSP__COPYFP(b, d);

   *bits = b & ((((stbsp__uint64)1) << 52) - 1);
   *expo = (stbsp__int32)(((b >> 52) & 2047) - 1023);

   return (stbsp__int32)((stbsp__uint64) b >> 63);
}

static double const stbsp__bot[23] = {
   1e+000, 1e+001, 1e+002, 1e+003, 1e+004, 1e+005, 1e+006, 1e+007, 1e+008, 1e+009, 1e+010, 1e+011,
   1e+012, 1e+013, 1e+014, 1e+015, 1e+016, 1e+017, 1e+018, 1e+019, 1e+020, 1e+021, 1e+022
};
static double const stbsp__negbot[22] = {
   1e-001, 1e-002, 1e-003, 1e-004, 1e-005, 1e-006, 1e-007, 1e-008, 1e-009, 1e-010, 1e-011,
   1e-012, 1e-013, 1e-014, 1e-015, 1e-016, 1e-017, 1e-018, 1e-019, 1e-020, 1e-021, 1e-022
};
static double const stbsp__negboterr[22] = {
   -5.551115123125783e-018,  -2.0816681711721684e-019, -2.0816681711721686e-020, -4.7921736023859299e-021, -8.1803053914031305e-022, 4.5251888174113741e-023,
   4.5251888174113739e-024,  -2.0922560830128471e-025, -6.2281591457779853e-026, -3.6432197315497743e-027, 6.0503030718060191e-028,  2.0113352370744385e-029,
   -3.0373745563400371e-030, 1.1806906454401013e-032,  -7.7705399876661076e-032, 2.0902213275965398e-033,  -7.1542424054621921e-034, -7.1542424054621926e-035,
   2.4754073164739869e-036,  5.4846728545790429e-037,  9.2462547772103625e-038,  -4.8596774326570872e-039
};
static double const stbsp__top[13] = {
   1e+023, 1e+046, 1e+069, 1e+092, 1e+115, 1e+138, 1e+161, 1e+184, 1e+207, 1e+230, 1e+253, 1e+276, 1e+299
};
static double const stbsp__negtop[13] = {
   1e-023, 1e-046, 1e-069, 1e-092, 1e-115, 1e-138, 1e-161, 1e-184, 1e-207, 1e-230, 1e-253, 1e-276, 1e-299
};
static double const stbsp__toperr[13] = {
   8388608,
   6.8601809640529717e+028,
   -7.253143638152921e+052,
   -4.3377296974619174e+075,
   -1.5559416129466825e+098,
   -3.2841562489204913e+121,
   -3.7745893248228135e+144,
   -1.7356668416969134e+167,
   -3.8893577551088374e+190,
   -9.9566444326005119e+213,
   6.3641293062232429e+236,
   -5.2069140800249813e+259,
   -5.2504760255204387e+282
};
static double const stbsp__negtoperr[13] = {
   3.9565301985100693e-040,  -2.299904345391321e-063,  3.6506201437945798e-086,  1.1875228833981544e-109,
   -5.0644902316928607e-132, -6.7156837247865426e-155, -2.812077463003139e-178,  -5.7778912386589953e-201,
   7.4997100559334532e-224,  -4.6439668915134491e-247, -6.3691100762962136e-270, -9.436808465446358e-293,
   8.0970921678014997e-317
};

#if defined(_MSC_VER) && (_MSC_VER <= 1200)
static stbsp__uint64 const stbsp__powten[20] = {
   1,
   10,
   100,
   1000,
   10000,
   100000,
   1000000,
   10000000,
   100000000,
   1000000000,
   10000000000,
   100000000000,
   1000000000000,
   10000000000000,
   100000000000000,
   1000000000000000,
   10000000000000000,
   100000000000000000,
   1000000000000000000,
   10000000000000000000U
};
#define stbsp__tento19th ((stbsp__uint64)1000000000000000000)
#else
static stbsp__uint64 const stbsp__powten[20] = {
   1,
   10,
   100,
   1000,
   10000,
   100000,
   1000000,
   10000000,
   100000000,
   1000000000,
   10000000000ULL,
   100000000000ULL,
   1000000000000ULL,
   10000000000000ULL,
   100000000000000ULL,
   1000000000000000ULL,
   10000000000000000ULL,
   100000000000000000ULL,
   1000000000000000000ULL,
   10000000000000000000ULL
};
#define stbsp__tento19th (1000000000000000000ULL)
#endif

#define stbsp__ddmulthi(oh, ol, xh, yh)                            \
   {                                                               \
      double ahi = 0, alo, bhi = 0, blo;                           \
      stbsp__int64 bt;                                             \
      oh = xh * yh;                                                \
      STBSP__COPYFP(bt, xh);                                       \
      bt &= ((~(stbsp__uint64)0) << 27);                           \
      STBSP__COPYFP(ahi, bt);                                      \
      alo = xh - ahi;                                              \
      STBSP__COPYFP(bt, yh);                                       \
      bt &= ((~(stbsp__uint64)0) << 27);                           \
      STBSP__COPYFP(bhi, bt);                                      \
      blo = yh - bhi;                                              \
      ol = ((ahi * bhi - oh) + ahi * blo + alo * bhi) + alo * blo; \
   }

#define stbsp__ddtoS64(ob, xh, xl)          \
   {                                        \
      double ahi = 0, alo, vh, t;           \
      ob = (stbsp__int64)xh;                \
      vh = (double)ob;                      \
      ahi = (xh - vh);                      \
      t = (ahi - xh);                       \
      alo = (xh - (ahi - t)) - (vh + t);    \
      ob += (stbsp__int64)(ahi + alo + xl); \
   }

#define stbsp__ddrenorm(oh, ol) \
   {                            \
      double s;                 \
      s = oh + ol;              \
      ol = ol - (s - oh);       \
      oh = s;                   \
   }

#define stbsp__ddmultlo(oh, ol, xh, xl, yh, yl) ol = ol + (xh * yl + xl * yh);

#define stbsp__ddmultlos(oh, ol, xh, yl) ol = ol + (xh * yl);

static void stbsp__raise_to_power10(double *ohi, double *olo, double d, stbsp__int32 power) // power can be -323 to +350
{
   double ph, pl;
   if ((power >= 0) && (power <= 22)) {
      stbsp__ddmulthi(ph, pl, d, stbsp__bot[power]);
   } else {
      stbsp__int32 e, et, eb;
      double p2h, p2l;

      e = power;
      if (power < 0)
         e = -e;
      et = (e * 0x2c9) >> 14; /* %23 */
      if (et > 13)
         et = 13;
      eb = e - (et * 23);

      ph = d;
      pl = 0.0;
      if (power < 0) {
         if (eb) {
            --eb;
            stbsp__ddmulthi(ph, pl, d, stbsp__negbot[eb]);
            stbsp__ddmultlos(ph, pl, d, stbsp__negboterr[eb]);
         }
         if (et) {
            stbsp__ddrenorm(ph, pl);
            --et;
            stbsp__ddmulthi(p2h, p2l, ph, stbsp__negtop[et]);
            stbsp__ddmultlo(p2h, p2l, ph, pl, stbsp__negtop[et], stbsp__negtoperr[et]);
            ph = p2h;
            pl = p2l;
         }
      } else {
         if (eb) {
            e = eb;
            if (eb > 22)
               eb = 22;
            e -= eb;
            stbsp__ddmulthi(ph, pl, d, stbsp__bot[eb]);
            if (e) {
               stbsp__ddrenorm(ph, pl);
               stbsp__ddmulthi(p2h, p2l, ph, stbsp__bot[e]);
               stbsp__ddmultlos(p2h, p2l, stbsp__bot[e], pl);
               ph = p2h;
               pl = p2l;
            }
         }
         if (et) {
            stbsp__ddrenorm(ph, pl);
            --et;
            stbsp__ddmulthi(p2h, p2l, ph, stbsp__top[et]);
            stbsp__ddmultlo(p2h, p2l, ph, pl, stbsp__top[et], stbsp__toperr[et]);
            ph = p2h;
            pl = p2l;
         }
      }
   }
   stbsp__ddrenorm(ph, pl);
   *ohi = ph;
   *olo = pl;
}

// given a float value, returns the significant bits in bits, and the position of the
//   decimal point in decimal_pos.  +/-INF and NAN are specified by special values
//   returned in the decimal_pos parameter.
// frac_digits is absolute normally, but if you want from first significant digits (got %g and %e), or in 0x80000000
static stbsp__int32 stbsp__real_to_str(char const **start, stbsp__uint32 *len, char *out, stbsp__int32 *decimal_pos, double value, stbsp__uint32 frac_digits)
{
   double d;
   stbsp__int64 bits = 0;
   stbsp__int32 expo, e, ng, tens;

   d = value;
   STBSP__COPYFP(bits, d);
   expo = (stbsp__int32)((bits >> 52) & 2047);
   ng = (stbsp__int32)((stbsp__uint64) bits >> 63);
   if (ng)
      d = -d;

   if (expo == 2047) // is nan or inf?
   {
      *start = (bits & ((((stbsp__uint64)1) << 52) - 1)) ? "nanNAN" : "infINF";
      *decimal_pos = STBSP__SPECIAL;
      *len = 3;
      return ng;
   }

   if (expo == 0) // is zero or denormal
   {
      if (((stbsp__uint64) bits << 1) == 0) // do zero
      {
         *decimal_pos = 1;
         *start = out;
         out[0] = '0';
         *len = 1;
         return ng;
      }
      // find the right expo for denormals
      {
         stbsp__int64 v = ((stbsp__uint64)1) << 51;
         while ((bits & v) == 0) {
            --expo;
            v >>= 1;
         }
      }
   }

   // find the decimal exponent as well as the decimal bits of the value
   {
      double ph, pl;

      // log10 estimate - very specifically tweaked to hit or undershoot by no more than 1 of log10 of all expos 1..2046
      tens = expo - 1023;
      tens = (tens < 0) ? ((tens * 617) / 2048) : (((tens * 1233) / 4096) + 1);

      // move the significant bits into position and stick them into an int
      stbsp__raise_to_power10(&ph, &pl, d, 18 - tens);

      // get full as much precision from double-double as possible
      stbsp__ddtoS64(bits, ph, pl);

      // check if we undershot
      if (((stbsp__uint64)bits) >= stbsp__tento19th)
         ++tens;
   }

   // now do the rounding in integer land
   frac_digits = (frac_digits & 0x80000000) ? ((frac_digits & 0x7ffffff) + 1) : (tens + frac_digits);
   if ((frac_digits < 24)) {
      stbsp__uint32 dg = 1;
      if ((stbsp__uint64)bits >= stbsp__powten[9])
         dg = 10;
      while ((stbsp__uint64)bits >= stbsp__powten[dg]) {
         ++dg;
         if (dg == 20)
            goto noround;
      }
      if (frac_digits < dg) {
         stbsp__uint64 r;
         // add 0.5 at the right position and round
         e = dg - frac_digits;
         // 1 <= e <= dg <= 19: a 20-digit value skips rounding.
         r = stbsp__powten[e];
         bits = bits + (r / 2);
         if ((stbsp__uint64)bits >= stbsp__powten[dg])
            ++tens;
         bits /= r;
      }
   noround:;
   }

   // kill long trailing runs of zeros
   if (bits) {
      stbsp__uint32 n;
      for (;;) {
         if (bits <= 0xffffffff)
            break;
         if (bits % 1000)
            goto donez;
         bits /= 1000;
      }
      n = (stbsp__uint32)bits;
      while ((n % 1000) == 0)
         n /= 1000;
      bits = n;
   donez:;
   }

   // convert to string
   out += STBSP__DIGIT_SPACE;
   e = 0;
   for (;;) {
      stbsp__uint32 n;
      char *o = out - 8;
      // Every chunk below the leading one occupies eight digits. Pairs overwrite the zeros from the right.
      if (bits >= 100000000)
      {
         n = (stbsp__uint32)(bits % 100000000);
         bits /= 100000000;
#if STBSP__WORD_BYTES == 8 && !defined(STB_SPRINTF_NOUNALIGNED)
         stbsp__write64(o, 0x3030303030303030ULL);
#else
         stbsp__fill_chars(o, '0', 8);
#endif
      }
      else
      {
         n = (stbsp__uint32)bits;
         bits = 0;
      }
      while (n) {
         out -= 2;
         stbsp__write_digit_pair(out, n % 100);
         n /= 100;
         e += 2;
      }
      if (bits == 0) {
         if ((e) && (out[0] == '0')) {
            ++out;
            --e;
         }
         break;
      }
      e += (stbsp__int32)(out - o);
      out = o;
   }

   *decimal_pos = tens;
   *start = out;
   *len = e;
   return ng;
}

#undef stbsp__ddmulthi
#undef stbsp__ddrenorm
#undef stbsp__ddmultlo
#undef stbsp__ddmultlos
#undef STBSP__SPECIAL
#undef STBSP__DIGIT_SPACE
#undef STBSP__COPYFP

#endif // STB_SPRINTF_NOFLOAT

// clean up
#undef STBSP__WORD_BYTES
#undef stbsp__copy_word
#undef stbsp__copy8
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
