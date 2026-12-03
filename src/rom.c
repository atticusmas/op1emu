/* open-field emulator: the BF707 boot ROM's library, in high-level emulation.
 *
 * The firmware calls 59 functions in the processor's boot ROM (0x04000000..): the compiler's run-time support
 * (soft float, integer and 64-bit division), parts of the C library (memcpy, strcmp, ...) and of libm. The ROM is
 * not in the firmware file and we do not have it, so each function is done here from what it must be.
 * How each was named: by its call sites in the firmware (the arguments set up before the call and the use of the
 * result after it); research/emulator.md lists the evidence. Names marked GUESS are the least sure.
 * A ROM function with no entry here stops the emulator with its address and caller.
 */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "emu.h"

static float f_of (u32 w) { float f; memcpy (&f, &w, 4); return f; }
static u32 w_of (float f) { u32 w; memcpy (&w, &f, 4); return w; }
static void ret (u32 v) { DREG (0) = v; PCREG = RETSREG; }
static void ret64 (u64 v) { DREG (0) = (u32) v; DREG (1) = (u32) (v >> 32); PCREG = RETSREG; }

static int fsat_i32 (float x)
{
  if (isnan (x)) return 0;
  if (x >= 2147483648.0f) return 0x7fffffff;
  if (x <= -2147483648.0f) return (int) 0x80000000;
  return (int) x;
}

struct romfn { u32 addr; const char *name; int (*fn) (u32 a); u64 calls; };
static struct romfn *find (u32 a);

/* floating point (IEEE single on the host), with the boot ROM's own rules where they differ from IEEE's.
   Each rule below was measured against the ROM's code (op1emu --rom-compare and --rom-call on the owner's capture
   of the ROM; research/emulator.md, "The boot ROM: rom.c against the real ROM"): add, subtract and multiply round
   as the host does (identical on thousands of random and edge inputs); the NaNs they give back, and the divide's
   handling of denormals, are the ROM's. (On the divide's denormals: the op's exponent field is 0, its value is taken
   as (1 + m 2^-23) 2^-127.) */
#define F_NAN_ROM 0xffffffffu       /* the NaN the ROM makes of an invalid operation (Inf - Inf, 0 * Inf, 0 / 0) */
static int is_nan_w (u32 w) { return (w & 0x7fffffff) > 0x7f800000; }
/* add: a NaN operand is given back as it is (a signalling NaN is not quieted); of two NaNs, the one larger in
   magnitude (its bits as an integer); two of the same magnitude and opposite signs give the ROM's NaN, as Inf - Inf */
static u32 rom_fadd_w (u32 x, u32 y)
{
  if (is_nan_w (x) || is_nan_w (y)) {
    u32 mx = x & 0x7fffffff, my = y & 0x7fffffff;
    return mx == my ? (x == y ? x : F_NAN_ROM) : my > mx ? y : x;
  }
  float r = f_of (x) + f_of (y);
  return isnan (r) ? F_NAN_ROM : w_of (r);
}
static int r_fadd (u32 a) { ret (rom_fadd_w (DREG (0), DREG (1))); return 1; }
/* subtract: the add with the second operand's sign flipped, NaNs too */
static int r_fsub (u32 a) { ret (rom_fadd_w (DREG (0), DREG (1) ^ 0x80000000)); return 1; }
/* multiply: a NaN operand is given back with the product's sign (the operands' signs XORed), but against a zero or
   another NaN; Inf times NaN (Inf first) is invalid */
static int r_fmul (u32 a)
{
  u32 x = DREG (0), y = DREG (1), s = (x ^ y) & 0x80000000;
  int xz = !(x & 0x7fffffff), yz = !(y & 0x7fffffff);
  if ((x & 0x7f800000) == 0x7f800000) {
    if (yz || is_nan_w (y)) { ret (F_NAN_ROM); return 1; }
    ret (is_nan_w (x) ? (x & 0x7fffffff) | s : s | 0x7f800000); return 1;
  }
  if ((y & 0x7f800000) == 0x7f800000) { ret (xz ? F_NAN_ROM : is_nan_w (y) ? (y & 0x7fffffff) | s : s | 0x7f800000); return 1; }
  ret (w_of (f_of (x) * f_of (y)));
  return 1;
}
/* divide: any NaN, Inf / Inf and 0 / 0 give the ROM's NaN; a divisor of exactly +-1 gives the dividend back (a
   denormal too); otherwise a denormal operand is taken as if its exponent were the smallest normal one with the
   hidden bit set and its exponent field as it is, 0 ((1 + m 2^-23) 2^-127), the quotient is rounded to nearest even, and a quotient below the normal
   range, or of exactly 2^-126, is flushed to a signed zero */
static int r_fdiv (u32 a)
{
  u32 x = DREG (0), y = DREG (1), s = (x ^ y) & 0x80000000;
  u32 ex = x >> 23 & 0xff, ey = y >> 23 & 0xff;
  if (is_nan_w (x) || is_nan_w (y)) { ret (F_NAN_ROM); return 1; }
  if ((y & 0x7fffffff) == 0x3f800000) { ret (x ^ (y & 0x80000000)); return 1; }
  if (ex == 0xff) { ret (ey == 0xff ? F_NAN_ROM : s | 0x7f800000); return 1; }
  if (ey == 0xff) { ret (s); return 1; }
  if (!(x & 0x7fffffff)) { ret ((y & 0x7fffffff) ? s : F_NAN_ROM); return 1; }
  if (!(y & 0x7fffffff)) { ret (s | 0x7f800000); return 1; }
  if (ex && ey) {                                    /* both normal: IEEE's quotient, a denormal one flushed */
    float q = f_of (x) / f_of (y);
    ret (fabsf (q) <= 1.17549435e-38f ? s : w_of (q)); return 1;      /* 2^-126 itself is flushed too */
  }
  u64 mx = (x & 0x7fffff) | 0x800000, my = (y & 0x7fffff) | 0x800000;
  int e = (int) ex - (int) ey;
  u64 n = mx << 27, q = n / my, sticky = (n % my) != 0;
  int sh = q >= (1ull << 27) ? 4 : 3;
  int ef = e + (sh == 4 ? 127 : 126);
  if (ef <= 0) { ret (s); return 1; }
  u64 m = q >> sh, rest = q & ((1u << sh) - 1), half = 1u << (sh - 1);
  if (rest > half || (rest == half && (sticky || (m & 1)))) m++;
  if (m >= (1u << 24)) { m >>= 1; ef++; }
  if (ef >= 0xff) { ret (s | 0x7f800000); return 1; }
  if (ef == 1 && !(m & 0x7fffff)) { ret (s); return 1; }
  ret (s | (u32) ef << 23 | (u32) (m & 0x7fffff));
  return 1;
}
static int r_i2f (u32 a) { ret (w_of ((float) (int) DREG (0))); return 1; }
static int r_u2f (u32 a) { ret (w_of ((float) DREG (0))); return 1; }
/* the conversions to integers saturate a NaN by its sign, as an Inf (measured) */
static int r_f2i (u32 a)
{
  u32 w = DREG (0);
  ret (is_nan_w (w) ? (w >> 31 ? 0x80000000u : 0x7fffffffu) : (u32) fsat_i32 (f_of (w)));
  return 1;
}
/* 0x0402101c float to unsigned (measured): the sign is not looked at; below 1.0, 0; up to 2^24 the magnitude with its
   fraction dropped (-1.5 gives 1); above, the 24 significant bits shifted left by (exponent - 23), the shift taken
   as the core's register shifts take theirs, a 6-bit signed count (so 5e9 gives 5e9 - 2^32, 2^64 gives 1, 2^32 0);
   +Inf gives 0xffffffff, -Inf and the NaNs 0 */
static int r_f2u (u32 a)
{
  u32 w = DREG (0), e = w >> 23 & 0xff, m = (w & 0x7fffff) | 0x800000;
  if (e == 0xff) { ret (w == 0x7f800000 ? 0xffffffffu : 0); return 1; }
  if (e < 127) { ret (0); return 1; }
  int sh = (int) e - 150;
  if (sh >= 0) { sh &= 63; if (sh >= 32) sh -= 64; }
  ret (sh >= 0 ? m << sh : -sh >= 32 ? 0 : m >> -sh);
  return 1;
}
static int r_f2fr16 (u32 a)
{
  u32 w = DREG (0);
  if (is_nan_w (w)) { ret (w >> 31 ? 0xffff8000u : 0x7fff); return 1; }
  float x = f_of (w) * 32768.0f;
  int v = x >= 32767.0f ? 32767 : x <= -32768.0f ? -32768 : (int) x;
  ret ((u32) v);
  return 1;
}
static int r_f2fr32 (u32 a)
{
  u32 w = DREG (0);
  if (is_nan_w (w)) { ret (w >> 31 ? 0x80000000u : 0x7fffffffu); return 1; }
  double x = (double) f_of (w) * 2147483648.0;
  ret (x >= 2147483647.0 ? 0x7fffffff : x <= -2147483648.0 ? 0x80000000 : (u32) (int) x);
  return 1;
}
/* 0x04021bdc (measured): a signed 32-bit value with 15 fraction bits to float (a fract16 the caller has widened, or
   more): its magnitude (saturated: 0x80000000 is taken as 0x7fffffff), cut to 24 significant bits (truncated, not
   rounded), times 2^-15, then the sign */
static int r_fr16_2f (u32 a)
{
  int32_t v = (int32_t) DREG (0);
  u32 mag = v < 0 ? (v == INT32_MIN ? 0x7fffffffu : (u32) -v) : (u32) v;
  int bits = mag ? 32 - __builtin_clz (mag) : 0;
  if (bits > 24) mag &= ~((1u << (bits - 24)) - 1);
  float f = (float) mag / 32768.0f;
  ret (w_of (v < 0 ? -f : f));
  return 1;
}
/* 0x040217d0 (measured): a >= b (equal values, +0 and -0 too, give CC 1; a NaN gives 0) */
static int r_fgt (u32 a) { CCREG = f_of (DREG (0)) >= f_of (DREG (1)); PCREG = RETSREG; return 1; }
static int r_flt (u32 a) { CCREG = f_of (DREG (0)) < f_of (DREG (1)); PCREG = RETSREG; return 1; }
/* libm: the host's functions (they differ from the ROM's by an ulp in a fraction of cases: research/emulator.md),
   with the ROM's rules at the edges (measured): a log of any negative number (Inf and denormals too) is -Inf, of
   +Inf the log of the largest float, and a denormal counts as (1 + m 2^-23) 2^-127; exp of a NaN is the ROM's NaN
   and a result below the normal range is 0; sin and cos of an Inf or a NaN are 0 */
static float rom_log_arg (u32 w, int *neg_inf)
{
  *neg_inf = 0;
  if (!(w & 0x7fffffff) || (w >> 31 && !is_nan_w (w))) { *neg_inf = 1; return 0; }
  if (w == 0x7f800000) return f_of (0x7f7fffff);
  if ((w >> 23 & 0xff) == 0) return ldexpf (1.0f + (float) (w & 0x7fffff) / 8388608.0f, -127);
  return f_of (w);
}
static int r_log10f (u32 a)
{
  int ni; float x = rom_log_arg (DREG (0), &ni);
  ret (ni ? 0xff800000u : w_of (log10f (x))); return 1;
}
static int r_logf (u32 a)
{
  int ni; float x = rom_log_arg (DREG (0), &ni);
  ret (ni ? 0xff800000u : w_of (logf (x))); return 1;
}
static int r_expf (u32 a)
{
  u32 w = DREG (0);
  if (is_nan_w (w) && !(w >> 31)) { ret (F_NAN_ROM); return 1; }
  float r = expf (f_of (w));
  ret (r < 1.17549435e-38f ? 0 : w_of (r)); return 1;
}
static int r_cosf (u32 a) { u32 w = DREG (0); ret ((w & 0x7f800000) == 0x7f800000 ? 0 : w_of (cosf (f_of (w)))); return 1; }
static int r_sinf (u32 a) { u32 w = DREG (0); ret ((w & 0x7f800000) == 0x7f800000 ? 0 : w_of (sinf (f_of (w)))); return 1; }
/* 0x04010d54 asinf: one call (0x8c063ff0), Box2D's b2PolygonShape (b2PolygonShape.cpp:195): the cross product of
   two edge normals clamped to [-1, 1] ("keep asinf happy" in Box2D's source) and the angle compared with
   b2_angularSlop (2 degrees, 0.0349). acosf made the assertion fail. */
/* outside [-1, 1], and for an Inf or a NaN, the ROM gives 0; at +-1 the nearest float to pi/2 (measured) */
static int r_asinf (u32 a)
{
  u32 w = DREG (0);
  if ((w & 0x7fffffff) > 0x3f800000) { ret (0); return 1; }
  if ((w & 0x7fffffff) == 0x3f800000) { ret ((w & 0x80000000) | 0x3fc90fdb); return 1; }
  ret (w_of (asinf (f_of (w)))); return 1;
}
/* 0x040175a4 floorf (GUESS; truncf gives the same for the positive values): splitting a float into two 32-bit
   words (0x8c08914e: x * 2^32, f, to uint, x - f(x), ...), rounding as f(x * k + 0.5) (0x8d51137c), the tempo
   screen (0x8fc37bda) */
/* the ROM's (measured): a NaN gives +-2^31 by its sign, -0 gives +0, numbers from 2^23 up and the Infs as they are */
static int r_floorf (u32 a)
{
  u32 w = DREG (0);
  if (is_nan_w (w)) { ret (w >> 31 ? 0xcf000000u : 0x4f000000u); return 1; }
  if ((w >> 23 & 0xff) >= 150) { ret (w); return 1; }
  float r = floorf (f_of (w));
  ret (r == 0 ? 0 : w_of (r)); return 1;
}
/* 0x04011354 atan2f (GUESS): its result is divided by 2 pi right after (0x8d51126e), a phase from two values */
static int r_atan2f (u32 a) { ret (w_of (atan2f (f_of (DREG (0)), f_of (DREG (1))))); return 1; }
/* 0x04017868 frexpf (GUESS): called with a pointer to an int in R1, which is compared with 0x4000 after
   (0x8c0890d4, number formatting next to ldexp-like calls) */
/* the ROM's works on the bits (measured): +-0 gives +0 and 0; otherwise the exponent field becomes 126 (the
   fraction bits kept, denormals, Infs and NaNs alike) and the exponent given is the field less 126 (-126 for a
   denormal, 129 for an Inf or a NaN) */
static int r_frexpf (u32 a)
{
  u32 w = DREG (0);
  if (!(w & 0x7fffffff)) { mem_write32 (DREG (1), 0); ret (0); return 1; }
  u32 e = w >> 23 & 0xff;
  mem_write32 (DREG (1), (u32) ((int) (e ? e : 0) - 126));
  ret ((w & 0x807fffff) | 0x3f000000); return 1;
}
/* 0x04020f84 float to double (GUESS): scanf's 'L' case stores its R1:R0 as 8 bytes (0x8fcc4822) */
static int r_f2d (u32 a)
{
  u32 w = DREG (0);
  if (is_nan_w (w)) {
    /* a NaN's 23 fraction bits m land as R1 = sign | 0x7ff00000 | m, R0 = m << 9 (measured) */
    u32 m = w & 0x7fffff;
    DREG (1) = (w & 0x80000000) | 0x7ff00000 | m; ret (m << 9); return 1;
  }
  double d = f_of (w); u64 b; memcpy (&b, &d, 8);
  DREG (1) = (u32) (b >> 32); ret ((u32) b); return 1;
}
/* 0x0402173c unsigned 64-bit to float (GUESS): applied to what 0x8fca830c gives back in R1:R0 (0x8fc9edf0) */
static int r_u64_2f (u32 a) { ret (w_of ((float) (((u64) DREG (1) << 32) | DREG (0)))); return 1; }
/* the ROM's (measured): a denormal gives a zero of its sign, a negative number (not -0) 0xffffff00 | its exponent
   field, a NaN is given back; the host's sqrtf is correctly rounded, the ROM's is not always (an ulp in about a
   quarter of the cases) */
static int r_sqrtf (u32 a)
{
  u32 w = DREG (0), e = w >> 23 & 0xff;
  if (e == 0) { ret (w & 0x80000000); return 1; }
  if (w >> 31) { ret (0xffffff00u | e); return 1; }
  if (is_nan_w (w)) { ret (w); return 1; }
  ret (w_of (sqrtf (f_of (w)))); return 1;
}
static int r_modff (u32 a)
{
  u32 w = DREG (0);
  float ip, fr = modff (f_of (w), &ip);
  mem_write32 (DREG (1), is_nan_w (w) ? w : w_of (ip));
  ret (is_nan_w (w) ? (w & 0x80000000) : w_of (fr)); return 1;     /* a NaN: a zero of its sign, and itself as the whole part */
}
static int r_fmodf (u32 a) { ret (w_of (fmodf (f_of (DREG (0)), f_of (DREG (1))))); return 1; }

/* integers. A divisor of 0 gives 0. A divisor of -1 gives 0 - n and a remainder of 0 without dividing: C leaves
   INT_MIN / -1 undefined, x86-64 traps on it (SIGFPE), and ARM64's divide gives INT_MIN, which 0 - n keeps. */
static int r_sdiv (u32 a) { int d = DREG (1); ret (d == -1 ? 0u - DREG (0) : d ? (u32) ((int) DREG (0) / d) : 0); return 1; }
static int r_udiv (u32 a) { u32 d = DREG (1); ret (d ? DREG (0) / d : 0); return 1; }
static int r_smod (u32 a) { int d = DREG (1); ret (d == -1 ? 0 : d ? (u32) ((int) DREG (0) % d) : 0); return 1; }
static int r_umod (u32 a) { u32 d = DREG (1); ret (d ? DREG (0) % d : 0); return 1; }
static int r_udivmod (u32 a)
{
  u32 n = DREG (0), d = DREG (1);
  DREG (0) = d ? n / d : 0; DREG (1) = d ? n % d : 0; PCREG = RETSREG; return 1;
}
static int r_sdivmod (u32 a)
{
  int n = DREG (0), d = DREG (1);
  if (d == -1) { DREG (0) = 0u - (u32) n; DREG (1) = 0; PCREG = RETSREG; return 1; }
  DREG (0) = d ? n / d : 0; DREG (1) = d ? n % d : 0; PCREG = RETSREG; return 1;
}
static int r_sdiv64 (u32 a)
{
  int64_t n = (int64_t) ((u64) DREG (1) << 32 | DREG (0)), d = (int64_t) ((u64) DREG (3) << 32 | DREG (2));
  ret64 (d == -1 ? 0 - (u64) n : d ? (u64) (n / d) : 0); return 1;
}
static int r_udiv64 (u32 a)
{
  u64 n = (u64) DREG (1) << 32 | DREG (0), d = (u64) DREG (3) << 32 | DREG (2);
  ret64 (d ? n / d : 0); return 1;
}

static int r_mul64 (u32 a)
{
  u64 x = (u64) DREG (1) << 32 | DREG (0), y = (u64) DREG (3) << 32 | DREG (2);
  ret64 (x * y); return 1;
}
/* 0x04022340 is a shift LEFT (measured: 0x0123456789abcdef by 1 gives 0x02468acf13579bde; 64 and more give 0).
   The firmware's clock calls it with a shift of 0 (the word at 0x840004b8 holds 0 on the unit), so the old guess, a
   shift right, did no harm there */
static int r_lshl64 (u32 a)
{
  u64 n = (u64) DREG (1) << 32 | DREG (0); u32 k = DREG (2);
  ret64 (k >= 64 ? 0 : n << k); return 1;
}

/* memory and strings */
void emu_cplb_check_range (u32 a, u32 n, int write);    /* src/emu.c: raises the fault the ROM's code would meet */
static int r_memcpy (u32 a)
{
  u32 d = DREG (0), s = DREG (1), n = DREG (2);
  emu_cplb_check_range (s, n, 0); emu_cplb_check_range (d, n, 1);
  u8 *ps = mem_ptr (s), *pd = mem_ptr (d), *ps2 = n ? mem_ptr (s + n - 1) : 0, *pd2 = n ? mem_ptr (d + n - 1) : 0;
  if (n && ps && pd && ps2 == ps + n - 1 && pd2 == pd + n - 1) { memmove (pd, ps, n); emu_code_write_range (d, n); }
  else if (d <= s) for (u32 i = 0; i < n; i++) mem_write8 (d + i, mem_read8 (s + i));
  else for (u32 i = n; i-- > 0;) mem_write8 (d + i, mem_read8 (s + i));
  ret (d); return 1;
}
static int r_memset (u32 a)
{
  u32 d = DREG (0), n = DREG (2); u8 c = DREG (1);
  emu_cplb_check_range (d, n, 1);
  if (n >= 0x8000) LOG ("rom: memset %08x, %u bytes of %02x, from %08x at %.3f s\n", d, n, c, RETSREG, (double) emu_time / CCLK_HZ);
  u8 *p = mem_ptr (d), *q = mem_ptr (d + n - 1);
  if (n && p && q && q - p == (long) n - 1) { memset (p, c, n); emu_code_write_range (d, n); }
  else for (u32 i = 0; i < n; i++) mem_write8 (d + i, c);
  ret (d); return 1;
}
static int r_memchr (u32 a)
{
  u32 s = DREG (0), n = DREG (2); u8 c = DREG (1);
  for (u32 i = 0; i < n; i++) if (mem_read8 (s + i) == c) { ret (s + i); return 1; }
  ret (0); return 1;
}
static int r_memcmp (u32 a)
{
  u32 x = DREG (0), y = DREG (1), n = DREG (2);
  emu_cplb_check_range (x, n, 0); emu_cplb_check_range (y, n, 0);
  for (u32 i = 0; i < n; i++) {
    int d = (int) mem_read8 (x + i) - (int) mem_read8 (y + i);
    if (d) { ret ((u32) d); return 1; }
  }
  ret (0); return 1;
}
static int r_strcmp (u32 a)
{
  u32 x = DREG (0), y = DREG (1);
  for (u32 i = 0;; i++) {
    int c1 = mem_read8 (x + i), c2 = mem_read8 (y + i);
    if (c1 != c2 || !c1) { ret ((u32) (c1 - c2)); return 1; }
  }
}
/* the ROM's strncmp answers -1, 0 or 1 (measured; strcmp and memcmp answer the bytes' difference) */
static int r_strncmp (u32 a)
{
  u32 x = DREG (0), y = DREG (1), n = DREG (2);
  for (u32 i = 0; i < n; i++) {
    int c1 = mem_read8 (x + i), c2 = mem_read8 (y + i);
    if (c1 != c2 || !c1) { ret (c1 < c2 ? 0xffffffffu : c1 > c2); return 1; }
  }
  ret (0); return 1;
}
/* 0x040201c4 and 0x040230c4 copy forward a byte at a time (measured with overlapping buffers: 0x04020218 is the
   memmove, these are not) and give back the destination. 0x040230c4 was taken for an 8-byte atomic store; it copies
   R2 bytes (the firmware's calls pass 5), so the old guess wrote 3 bytes past each destination */
static int r_copy_fwd (u32 a)
{
  u32 d = DREG (0), s = DREG (1), n = DREG (2);
  emu_cplb_check_range (s, n, 0); emu_cplb_check_range (d, n, 1);
  u8 *ps = mem_ptr (s), *pd = mem_ptr (d), *ps2 = n ? mem_ptr (s + n - 1) : 0, *pd2 = n ? mem_ptr (d + n - 1) : 0;
  if (n && ps && pd && ps2 == ps + n - 1 && pd2 == pd + n - 1 && (d + n <= s || s + n <= d || d <= s)) {
    memmove (pd, ps, n); emu_code_write_range (d, n);          /* no overlap, or overlap that a forward copy handles */
  } else
    for (u32 i = 0; i < n; i++) mem_write8 (d + i, mem_read8 (s + i));
  ret (d); return 1;
}
static int r_strcpy (u32 a)
{
  u32 d = DREG (0), s = DREG (1);
  for (u32 i = 0;; i++) { u8 c = mem_read8 (s + i); mem_write8 (d + i, c); if (!c) break; }
  ret (d); return 1;
}
static int r_strncpy (u32 a)
{
  u32 d = DREG (0), s = DREG (1), n = DREG (2), i = 0;
  for (; i < n; i++) { u8 c = mem_read8 (s + i); mem_write8 (d + i, c); if (!c) break; }
  for (; i < n; i++) mem_write8 (d + i, 0);
  ret (d); return 1;
}
static int r_strcat (u32 a)
{
  u32 d = DREG (0), s = DREG (1), e = d;
  while (mem_read8 (e)) e++;
  for (u32 i = 0;; i++) { u8 c = mem_read8 (s + i); mem_write8 (e + i, c); if (!c) break; }
  ret (d); return 1;
}
static int r_strchr (u32 a)
{
  u32 s = DREG (0); u8 c = DREG (1);
  for (;; s++) { u8 x = mem_read8 (s); if (x == c) { ret (s); return 1; } if (!x) { ret (0); return 1; } }
}
static int r_strrchr (u32 a)
{
  u32 s = DREG (0), last = 0; u8 c = DREG (1);
  for (;; s++) { u8 x = mem_read8 (s); if (x == c) last = s; if (!x) break; }
  ret (last); return 1;
}
static int r_strstr (u32 a)
{
  char h[4096], n[512];
  mem_read_str (DREG (0), h, sizeof h);
  mem_read_str (DREG (1), n, sizeof n);
  char *p = strstr (h, n);
  ret (p ? DREG (0) + (u32) (p - h) : 0); return 1;
}
static int r_strpbrk (u32 a)
{
  char set[256];
  mem_read_str (DREG (1), set, sizeof set);
  for (u32 p = DREG (0);; p++) {
    u8 c = mem_read8 (p);
    if (!c) { ret (0); return 1; }
    if (strchr (set, c)) { ret (p); return 1; }
  }
}
static int r_strlen (u32 a)
{
  u32 s = DREG (0), n = 0;
  while (mem_read8 (s + n)) n++;
  ret (n); return 1;
}
static int r_nop (u32 a) { PCREG = RETSREG; return 1; }
/* 0x0401d8e4: one call (0x8f00635a), a Q31 input clamped to 0.5, the answer k used as 0.25(1 + c·k + k²) and then
   inverted: a filter's k = tan(π/2 · x) (GUESS), saturated to Q31 */
/* measured on the ROM: tan(x) of a Q31 x in radians (tan 0.5 = 0x45ed3d6e), for |x| up to pi/4 (0x6487ed51, where
   it saturates to 0x7fffffff); beyond, 0. The ROM's own approximation is within about 16 of the Q31 result; this
   rounds tan in double */
static int r_tan_fr32 (u32 a)
{
  int32_t v = (int32_t) DREG (0);
  if (v > 0x6487ed51 || v < -0x6487ed51) { ret (0); return 1; }
  double q = tan ((double) v / 2147483648.0) * 2147483648.0;
  ret (q >= 2147483647.0 ? 0x7fffffff : q <= -2147483648.0 ? 0x80000000 : (u32) (int32_t) llrint (q));
  return 1;
}

/* Dinkumware's float helpers (the C library's number conversions use them): a float is two 16-bit halves, the
   high one (at +2) holding the sign, 8 exponent bits and 7 fraction bits. Codes: -1 finite, 0 zero, 1 Inf, 2 NaN.
   Read from their callers in the firmware's own copy of the library at 0x8fcc5754..0x8fcc590c (_FDunscale). */
static int fclass (float x) { return isnan (x) ? 2 : isinf (x) ? 1 : x == 0 ? 0 : -1; }
/* 0x04022e6c _FDtest (float *px) */
static int r_fdtest (u32 a)          /* the ROM's _FDtest also answers -2 for a denormal (measured); _FDscale does not */
{
  float x = f_of (mem_read32 (DREG (0)));
  ret ((u32) (fpclassify (x) == FP_SUBNORMAL ? -2 : fclass (x))); return 1;
}
/* 0x04023434 _FDscale (float *px, long lexp): *px times 2^lexp */
static int r_fdscale (u32 a)
{
  float x = f_of (mem_read32 (DREG (0)));
  if (!isnan (x) && !isinf (x) && x != 0) { x = ldexpf (x, (int) DREG (1)); mem_write32 (DREG (0), w_of (x)); }
  ret ((u32) fclass (x));
  return 1;
}
/* 0x04023564 _FDnorm (unsigned short *ps): normalise a denormal's fraction; the exponent it needs (1 for zero) */
static int r_fdnorm (u32 a)
{
  u32 p = DREG (0);
  u16 hi = mem_read16 (p + 2), lo = mem_read16 (p);
  u16 sign = hi & 0x8000;
  int xchar = 1;
  hi &= 0x7f;
  if (hi || lo) {
    for (; hi == 0; xchar -= 16) { hi = lo; lo = 0; }
    for (; hi < (1 << 7); --xchar) { hi = (u16) (hi << 1 | lo >> 15); lo <<= 1; }
    for (; (1 << 8) <= hi; ++xchar) { lo = (u16) (lo >> 1 | hi << 15); hi >>= 1; }
    hi &= 0x7f;
  }
  mem_write16 (p + 2, hi | sign);
  mem_write16 (p, lo);
  ret ((u32) (int) (short) xchar);
  return 1;
}

/* the compiler's switch: JUMP.a to it with R0 the value and P0 a table: N, N case values, the default target, N case
   targets (read from the tables at 0x8491b960 and 0x8491b990, printf's flag and length letters) */
/* 0x04000054 and 0x04000048: the ROM's OTP calls, through the table at the ROM's start (otp.cpp, 0x8c055234 and
   0x8c0552e2): an init with no arguments, and a read (R0 = 1, R1 = a 32-byte buffer) that answers 1 when it read;
   the caller then copies the unit's serial number (18 characters) from the buffer. The emulator answers a made-up
   serial, "EMULATOR0000000000": the unit's own is not here and is not wanted here. */
static int r_otp_init (u32 a) { ret (0); return 1; }
static int r_otp_read (u32 a)
{
  const char *fake = "EMULATOR0000000000";
  u32 b = DREG (1);
  for (int i = 0; i < 32; i++) mem_write8 (b + i, i < 18 ? fake[i] : 0);
  ret (1);
  return 1;
}
static int r_switch (u32 a)
{
  u32 t = PREG (0), n = mem_read32 (t), v = DREG (0);
  for (u32 i = 0; i < n && i < 4096; i++)
    if (mem_read32 (t + 4 + 4 * i) == v) { PCREG = mem_read32 (t + 4 + 4 * n + 4 + 4 * i); return 1; }
  PCREG = mem_read32 (t + 4 + 4 * n);
  return 1;
}

static struct romfn table[] = {
  { 0x040218e2, "fadd", r_fadd },
  { 0x040218e0, "fsub", r_fsub },
  { 0x04021ac0, "fmul", r_fmul },
  { 0x040219e4, "fdiv", r_fdiv },
  { 0x04021854, "int_to_float", r_i2f },
  { 0x040218a0, "uint_to_float", r_u2f },
  { 0x04020fd8, "float_to_int", r_f2i },
  { 0x0402101c, "float_to_uint (magnitude)", r_f2u },
  { 0x04021310, "float_to_fract16 GUESS", r_f2fr16 },
  { 0x040212cc, "float_to_fract32 GUESS", r_f2fr32 },
  { 0x04021bdc, "fix_x15_to_float", r_fr16_2f },
  { 0x040217d0, "float_greater_or_equal", r_fgt },
  { 0x040217fc, "float_less GUESS", r_flt },
  { 0x0401a450, "log10f", r_log10f },
  { 0x0401a76c, "logf", r_logf },
  { 0x04016a40, "expf", r_expf },
  { 0x04015188, "cosf", r_cosf },
  { 0x0401cfb8, "sinf", r_sinf },
  { 0x0401d7e0, "sqrtf GUESS", r_sqrtf },
  { 0x04017760, "fmodf GUESS", r_fmodf },
  { 0x0401adec, "modff", r_modff },
  { 0x04010d54, "asinf", r_asinf },
  { 0x040175a4, "floorf GUESS", r_floorf },
  { 0x04011354, "atan2f GUESS", r_atan2f },
  { 0x04017868, "frexpf GUESS", r_frexpf },
  { 0x04020f84, "float_to_double GUESS", r_f2d },
  { 0x0402173c, "uint64_to_float GUESS", r_u64_2f },
  { 0x0402058c, "int_div GUESS signed", r_sdiv },
  { 0x04020610, "uint_div GUESS unsigned", r_udiv },
  { 0x0402279c, "int_mod GUESS signed", r_smod },
  { 0x0402287c, "uint_mod GUESS unsigned", r_umod },
  { 0x04020b84, "uint_divmod GUESS", r_udivmod },
  { 0x04020a70, "int_divmod GUESS", r_sdivmod },
  { 0x04020b22, "int64_div GUESS", r_sdiv64 },
  { 0x04020c02, "uint64_div GUESS", r_udiv64 },
  { 0x04022340, "uint64_shift_left", r_lshl64 },
  { 0x040224a2, "int64_mul", r_mul64 },
  { 0x04020218, "memcpy", r_memcpy },
  { 0x04022ea8, "memset", r_memset },
  { 0x04023048, "memchr", r_memchr },
  { 0x04023068, "memcmp", r_memcmp },
  { 0x040231b4, "strcmp", r_strcmp },
  { 0x040232b4, "strncmp", r_strncmp },
  { 0x04023238, "strcpy", r_strcpy },
  { 0x040232e4, "strncpy", r_strncpy },
  { 0x0402319c, "strchr", r_strchr },
  { 0x04023384, "strrchr", r_strrchr },
  { 0x04023174, "strcat GUESS", r_strcat },
  { 0x040233c4, "strstr GUESS", r_strstr },
  { 0x04023364, "strpbrk", r_strpbrk },
  { 0x040201c4, "memcpy (forward bytes)", r_copy_fwd },
  { 0x04022a84, "switch by table", r_switch },
  { 0x04000054, "OTP init (ROM table)", r_otp_init },
  { 0x04000048, "OTP read (ROM table) with a made-up serial", r_otp_read },
  { 0x0401d8e4, "tan of a fract32", r_tan_fr32 },
  { 0x04022e6c, "_FDtest", r_fdtest },
  { 0x04023434, "_FDscale", r_fdscale },
  { 0x04023564, "_FDnorm", r_fdnorm },
  { 0x040230c4, "memcpy (forward bytes, small)", r_copy_fwd },
  { 0, 0, 0 }
};
static int r_strlen_unused (u32 a) __attribute__ ((unused));
static int r_strlen_unused (u32 a) { return r_strlen (a); }

static struct romfn *find (u32 a)
{
  for (struct romfn *r = table; r->addr; r++) if (r->addr == a) return r;
  return 0;
}

u32 emu_rom_trace = 0;     /* --rom-trace ADDR: log the calls of one ROM function */
static int rom_hook (u32 pc, void *arg)
{
  struct romfn *r = arg;
  r->calls++;
  /* emulator-timing: the ROM's own cycles. A call that costs more than a few microseconds (a long memcpy or memset)
     is not charged in one step: the time is burnt after the call returns, in steps an interrupt can enter between,
     as the unit's ROM code can be interrupted anywhere (src/timing.c, tm_rom_charge) */
  extern int tm_cpu, emu_rom_real; u64 tm_rom_cost (u32 pc);
  u64 cost = tm_cpu && !emu_rom_real ? tm_rom_cost (pc) : 0;
  u32 a0 = DREG (0), a1 = DREG (1), a2 = DREG (2), from = RETSREG;
  int done = r->fn (pc);
  if (pc == emu_rom_trace)
    LOG ("rom %s from %08x: R0 %08x R1 %08x R2 %08x -> R0 %08x R1 %08x CC %d\n", r->name, from, a0, a1, a2, DREG (0),
         DREG (1), CCREG);
  if (cost) { void tm_rom_charge (u64 cycles, int returned, const char *what); tm_rom_charge (cost, done && PCREG == from, r->name); }
  return done;
}

/* The ROM's data the firmware reads: the C library's (Dinkumware's, as ADI's run-time library is) character
 * tables, 16 bits a character from character 0, the entry for EOF before it:
 *   0x04023daa classification: _XD 0x01 hex digit, _UP 0x02, _SP 0x04 space, _PU 0x08 punctuation, _LO 0x10,
 *              _DI 0x20 digit, _CN 0x40 CR FF HT NL VT, _BB 0x80 other control characters
 *              (the firmware's number parser tests bit 5 for a digit at 0x8c04181a)
 *   0x04023fe6 tolower (used before indexing "0123456789abcdefghijklmnopqrstuvwxyz" at 0x8fcc6648)
 *   0x040241ea toupper (the third table, by elimination)
 * and three float constants at 0x04023fbc, 0x04023fc4, 0x04023fcc, compared against a float's bits with the
 * sign cleared in a classification at 0x8c064bce: taken as +Inf, a quiet NaN and a signalling NaN (GUESS). */
static void rom_data_init (void)
{
  mem_map (0x04023000, 0x2000);
  for (int c = -1; c < 256; c++) {
    u16 t = 0;
    if (c >= 0 && c < 0x20) t = (c >= 9 && c <= 13) ? 0x40 : 0x80;
    else if (c == 0x7f) t = 0x80;
    else if (c == ' ') t = 0x04;
    else if (c >= '0' && c <= '9') t = 0x21;
    else if (c >= 'A' && c <= 'F') t = 0x03;
    else if (c >= 'G' && c <= 'Z') t = 0x02;
    else if (c >= 'a' && c <= 'f') t = 0x11;
    else if (c >= 'g' && c <= 'z') t = 0x10;
    else if (c > 0x20 && c < 0x7f) t = 0x08;
    mem_write16 (0x04023daa + 2 * c, t);
    mem_write16 (0x04023fe6 + 2 * c, c < 0 ? 0xffff : (c >= 'A' && c <= 'Z') ? c + 32 : c);
    mem_write16 (0x040241ea + 2 * c, c < 0 ? 0xffff : (c >= 'a' && c <= 'z') ? c - 32 : c);
  }
  mem_write32 (0x04023fbc, 0x7f800000);
  mem_write32 (0x04023fc4, 0x7fc00000);
  mem_write32 (0x04023fcc, 0x7f800001);
}

/* --rom FILE: the boot ROM itself, from the owner's own capture of it (research/unit-capture.md: rom.bin, 512 KiB
   from 0x04000000). It is mapped where the firmware's CPLBs put it and the firmware's calls run its own code; the
   functions above are not used, but the two OTP calls (they drive the OTP controller, which is not modelled, and the
   unit's serial number is not wanted here). Without --rom (the default, and the only way for anyone without their
   own capture: the ROM is Analog Devices' and is never in the emulator's files) the functions above answer. */
const char *emu_rom_path;
int emu_rom_real;
int rom_map_file (const char *path)
{
  FILE *f = fopen (path, "rb");
  if (!f) { perror (path); return 1; }
  u8 *m = malloc (0x80000);
  size_t n = fread (m, 1, 0x80000, f);
  fclose (f);
  if (n != 0x80000) { fprintf (stderr, "%s: %zu bytes, a capture of the ROM has 524288\n", path, n); free (m); return 1; }
  mem_map (0x04000000, 0x80000);
  mem_write_buf (0x04000000, m, 0x80000);
  free (m);
  emu_rom_real = 1;
  return 0;
}
int rom_hle_call (u32 addr)
{
  struct romfn *r = find (addr);
  return r ? r->fn (addr) : 0;
}
const char *rom_hle_name (u32 addr)
{
  struct romfn *r = find (addr);
  return r ? r->name : "?";
}

void rom_init (void)
{
  if (emu_rom_path) {
    if (rom_map_file (emu_rom_path)) exit (1);
    for (struct romfn *r = table; r->addr; r++)
      if (r->addr < 0x04010000) hook_add (r->addr, rom_hook, r, r->name);
    LOG ("rom: the boot ROM's own code from %s (OTP calls answered by the emulator)\n", emu_rom_path);
    return;
  }
  rom_data_init ();
  for (struct romfn *r = table; r->addr; r++) hook_add (r->addr, rom_hook, r, r->name);
}

void rom_report (void)
{
  for (struct romfn *r = table; r->addr; r++)
    if (r->calls) LOG ("rom: %08x %-30s %llu calls\n", r->addr, r->name, (unsigned long long) r->calls);
}
