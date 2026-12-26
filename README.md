stb_sprintf
===========

single-file public domain (or MIT licensed) C runtime library compatible sprintf

This project discusses security-relevant bugs in public in Github Issues, and it may take significant time for security fixes to be implemented or merged. If this poses an unreasonable risk to your project, do not use stb libraries.

By Jeff Roberts.

<a name="stb_libs"></a>

FAQ
---

#### Why would you need this if sprintf already exists?

First off, it's *much* faster (see below). It's also much smaller than the CRT
versions code-space-wise. We've also added some simple improvements
that are super handy (commas in thousands, callbacks at buffer full,
for example). Finally, the format strings for MSVC and GCC differ
for 64-bit integers (among other small things), so this lets you use
the same format strings in cross platform code.

#### How big is it?

Approximate sizes added to a minimal C program (MSVC x64, /O2 /MT):

| | Code | Code + data |
|---|---:|---:|
| stbsp_sprintf only | 10.0 KiB | 12.2 KiB |
| stbsp_sprintf w/ no float or wide | 5.1 KiB | 5.8 KiB |
| Static CRT sprintf only | 25.3 KiB | 29.7 KiB |

#### How fast is it?

Compared with the static C runtime of MSVC 2026 (Windows, /O2 /MT), on two machines.
x64: AMD Threadripper PRO 7985WX. ARM64: Snapdragon X Plus X1P-64-100.

Speedup is the best static UCRT time divided by the best stb_sprintf
time over ten passes. The printers take turns going first on one
pinned core, using the same 4096-call batches of sampled inputs.

| sprintf format | Input | x64 | ARM64 |
|---|---|---:|---:|
| `"%d"` | 0 to 99 | 2.9x | 3.2x |
| `"%d"` | 32-bit signed | 3.4x | 3.9x |
| `"%24d"` | 32-bit signed | 4.3x | 3.8x |
| `"%I64d"` | 64-bit, in signed 32-bit range | 3.4x | 3.9x |
| `"%I64d"` | 64-bit, outside signed 32-bit range | 3.3x | 4.2x |
| `"%x"` | 32-bit unsigned | 4.1x | 5.6x |
| `"%08x"` | 32-bit unsigned | 4.4x | 5.9x |
| `"%016llx"` | 64-bit unsigned | 6.5x | 8.8x |
| `"%02u:%02u:%02u"` | time of day | 3.0x | 3.8x |
| `"%f"` | floats, 1e-10 to 1e+10 | 7.6x | 4.6x |
| `"%e"` | floats, 1e-10 to 1e+10 | 7.6x | 7.0x |
| `"%g"` | floats, 1e-10 to 1e+10 | 7.4x | 4.9x |
| `"%.9g"` | floats, 1e-10 to 1e+10 | 7.1x | 5.0x |
| `"%.17g"` | random normalized doubles | 24.1x | 21.2x |
| `"%f"` | doubles near 1e-300 | 19.7x | 19.6x |
| `"%f"` | doubles near 1e+300 \* | 75.5x | 63.6x |
| `"%e"` | doubles near 1e-300 | 13.7x | 11.0x |
| `"%e"` | doubles near 1e+300 | 12.4x | 10.0x |
| `"%.320f"` | doubles near 1e-300 \* | 69.1x | 56.4x |
| `"%a"` | random normalized doubles \* | 4.5x | 2.9x |
| `"%.13a"` | random normalized doubles | 4.6x | 3.3x |
| (no conversions) | 12-byte format string | 7.8x | 12.3x |
| `"%s"` | 12-byte argument | 3.2x | 3.7x |
| (no conversions) | 512-byte format string | 70.0x | 96.6x |
| `"%s"` | 512-byte argument | 1.3x | 1.6x |
| `"%s%s%s"` | three 64-byte strings | 2.6x | 2.1x |
| 64 bytes + `"%d"` | 32-bit signed | 14.8x | 15.9x |
| `"%s: %d (0x%08x)"` | "code", signed and unsigned int | 3.8x | 3.6x |

| snprintf format | Arguments | x64 | ARM64 |
|---|---|---:|---:|
| `"%u:%s"` | 64-byte string, 16-byte buffer | 2.2x | 2.3x |
| `"v=%u:%.3f"` | length only (NULL, 0) | 4.9x | 3.8x |

\* Both outputs round-trip for these samples, but the text can differ.
For %f, stb_sprintf pads with zeros after 18 significant digits
while the UCRT computes more digits. For %a, stb_sprintf omits
trailing fractional zeros.

#### What's the license?

These libraries are in the public domain. You can do anything you
want with them. You have no legal obligation
to do anything else, although I appreciate attribution.

They are also licensed under the MIT open source license, if you have lawyers
who are unhappy with public domain. Every source file includes an explicit
dual-license for you to choose from.

#### How do I use these libraries?

The idea behind single-header file libraries is that they're easy to distribute and deploy
because all the code is contained in a single file. By default, the .h files in here act as
their own header files, i.e. they declare the functions contained in the file but don't
actually result in any code getting compiled.

So in addition, you should select _exactly one_ C/C++ source file that actually instantiates
the code, preferably a file you're not editing frequently. This file should define a
specific macro (this is documented per-library) to actually enable the function definitions.
For example, to use stb_sprintf, you should have exactly one C/C++ file that doesn't
include stb_sprintf.h regularly, but instead does

    #define STB_SPRINTF_IMPLEMENTATION
    #include "stb_sprintf.h"

The right macro to define is pointed out right at the top of each of these libraries.

#### <a name="other_libs"></a> Are there other single-file public-domain/open source libraries with minimal dependencies out there?

[Yes.](https://github.com/nothings/single_file_libs)

#### If I wrap an stb library in a new library, does the new library have to be public domain/MIT?

No, because it's public domain you can freely relicense it to whatever license your new
library wants to be.

#### Some of these libraries seem redundant to existing open source libraries. Are they better somehow?

stb_sprintf is somewhat different from the other stb libraries
in that it is trying to be the final version of a sprintf - the
most general, the fastest, support all SIMD, etc. We aren't precious
about any of this, use whatever works best for you, and if you
see a place we could be better let us know.

#### Can I link directly to the table of stb libraries?

You can use [this URL](https://github.com/nothings/stb#stb_libs) to link directly to that list.

#### Why single-file headers?

Windows doesn't have standard directories where libraries
live. That makes deploying libraries in Windows a lot more
painful than open source developers on Unix-derivates generally
realize. (It also makes library dependencies a lot worse in Windows.)

There's also a common problem in Windows where a library was built
against a different version of the runtime library, which causes
link conflicts and confusion. Shipping the libs as headers means
you normally just compile them straight into your project without
making libraries, thus sidestepping that problem.

Making them a single file makes it very easy to just
drop them into a project that needs them. (Of course you can
still put them in a proper shared library tree if you want.)

Why not two files, one a header and one an implementation?
The difference between 10 files and 9 files is not a big deal,
but the difference between 2 files and 1 file is a big deal.
You don't need to zip or tar the files up, you don't have to
remember to attach *two* files, etc.

#### Why "stb"? Is this something to do with Set-Top Boxes?

No, they are just the initials for Sean's name, Sean T. Barrett.
This was not chosen out of egomania, but as a moderately sane
way of namespacing the filenames and source function names.

#### Do you have any advice on how to create my own single-file library?

Yes. https://github.com/nothings/stb/blob/master/docs/stb_howto.txt

#### Why public domain?

I prefer it over GPL, LGPL, BSD, zlib, etc. for many reasons.
Some of them are listed here:
https://github.com/nothings/stb/blob/master/docs/why_public_domain.md

#### Why C?

Primarily, because I use C, not C++. But it does also make it easier
for other people to use them from other languages.
