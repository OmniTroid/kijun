// Mirrors formal/Cxx/Sema/FloatArith.lean: floating-point arithmetic in software. A value
// is its encoding in its type's binary interchange format. Policy ([basic.fundamental]/12):
// the operations of ISO/IEC 60559, each exact result rounded once to nearest, ties to even,
// by the rounding that literals use (lex::roundFloat); no excess precision ([expr.pre]/6).
#include "lang.h"

namespace lang {

bool isFloating(Basic b) { return b == Basic::Float || b == Basic::Double || b == Basic::LongDouble; }

// Floating-point conversion rank, [conv.rank]/2.
u32 floatRank(Basic b) {
  return b == Basic::Float ? 1 : b == Basic::Double ? 2 : b == Basic::LongDouble ? 3 : 0;
}

// Policy (target): float is binary32, double binary64, long double as the target says.
FloatFormat formatOf(const Target& t, Basic b) {
  return b == Basic::Float ? kBinary32 : b == Basic::LongDouble ? t.longDouble : kBinary64;
}

namespace {

// A decoded encoding: Num is (-1)^neg * m * 2^e, with m = 0 a signed zero.
enum class FK : u8 { Nan, Inf, Num };
struct FVal {
  FK k;
  bool neg;
  u64 m;
  long long e;
};

FVal decode(FloatFormat f, u64 x) {
  bool neg = (x & f.signBit()) != 0;
  u64 mag = x & (f.signBit() - 1);
  u64 ex = mag >> f.fracBits();
  u64 fr = mag & ((1ull << f.fracBits()) - 1);
  long long bias = f.emax, frac = f.fracBits();
  if (ex == (1ull << f.expBits()) - 1) return FVal{fr == 0 ? FK::Inf : FK::Nan, neg, 0, 0};
  if (ex == 0) return FVal{FK::Num, neg, fr, 1 - bias - frac};  // subnormal
  return FVal{FK::Num, neg, fr | (1ull << f.fracBits()), static_cast<long long>(ex) - bias - frac};
}

bool isNaN(FloatFormat f, u64 x) { return decode(f, x).k == FK::Nan; }
bool isZero(FloatFormat f, u64 x) {
  FVal v = decode(f, x);
  return v.k == FK::Num && v.m == 0;
}
bool isSignaling(FloatFormat f, u64 x) { return isNaN(f, x) && !(x & f.quietBit()); }

u64 infinity(FloatFormat f, bool neg) { return (neg ? f.signBit() : 0) | f.infBits(); }
// Policy: a NaN operand gives itself, made quiet; an invalid operation gives the default
// NaN, positive and quiet with no payload.
u64 defaultNaN(FloatFormat f) { return f.infBits() | f.quietBit(); }
u64 quiet(FloatFormat f, u64 x) { return x | f.quietBit(); }

// (-1)^neg * num/den * 2^e rounded to the format, to nearest, ties to even; past the largest
// finite value it rounds to infinity.
u64 roundTo(FloatFormat f, bool neg, const BigNat& num, const BigNat& den, long long e) {
  u64 s = neg ? f.signBit() : 0;
  if (num.isZero()) return s;
  BigNat n = e >= 0 ? num.shl(static_cast<u64>(e)) : num.copy();
  BigNat d = e >= 0 ? den.copy() : den.shl(static_cast<u64>(-e));
  u64 bits;
  bool finite = lex::roundFloat(f, n, d, bits);
  n.release();
  d.release();
  return s | (finite ? bits : f.infBits());
}
u64 roundInt(FloatFormat f, bool neg, u64 m, long long e) {
  BigNat n = BigNat::of(m), one = BigNat::of(1);
  u64 r = roundTo(f, neg, n, one, e);
  n.release();
  one.release();
  return r;
}

// Two finite magnitudes scaled by the common power of two 2^min(e, g).
void align(const FVal& a, const FVal& b, BigNat& x, BigNat& y, long long& k) {
  k = a.e < b.e ? a.e : b.e;
  BigNat ma = BigNat::of(a.m), mb = BigNat::of(b.m);
  x = ma.shl(static_cast<u64>(a.e - k));
  y = mb.shl(static_cast<u64>(b.e - k));
  ma.release();
  mb.release();
}

u64 addV(FloatFormat f, const FVal& a, const FVal& b) {
  if (a.k == FK::Inf && b.k == FK::Inf) return a.neg == b.neg ? infinity(f, a.neg) : defaultNaN(f);
  if (a.k == FK::Inf) return infinity(f, a.neg);
  if (b.k == FK::Inf) return infinity(f, b.neg);
  BigNat x, y;
  long long k;
  align(a, b, x, y, k);
  bool neg = a.neg;
  bool zero;
  if (a.neg == b.neg) {
    x.add(y);
    zero = x.isZero();
  } else {
    int c = BigNat::cmp(x, y);
    zero = c == 0;
    if (c > 0) {
      x.sub(y);
    } else if (c < 0) {
      y.sub(x);
      BigNat t = x;
      x = y;
      y = t;
      neg = b.neg;
    }
  }
  u64 r;
  // an exact zero sum is +0 unless both operands are -0 (ISO/IEC 60559, 6.3)
  if (zero) r = a.neg && b.neg ? f.signBit() : 0;
  else {
    BigNat one = BigNat::of(1);
    r = roundTo(f, neg, x, one, k);
    one.release();
  }
  x.release();
  y.release();
  return r;
}

u64 mulV(FloatFormat f, const FVal& a, const FVal& b) {
  if (a.k == FK::Inf || b.k == FK::Inf) {
    if ((a.k == FK::Num && a.m == 0) || (b.k == FK::Num && b.m == 0)) return defaultNaN(f);
    return infinity(f, a.neg != b.neg);
  }
  BigNat ma = BigNat::of(a.m), mb = BigNat::of(b.m), one = BigNat::of(1);
  BigNat p = BigNat::mul(ma, mb);
  u64 r = roundTo(f, a.neg != b.neg, p, one, a.e + b.e);
  ma.release();
  mb.release();
  one.release();
  p.release();
  return r;
}

// Division by a nonzero divisor.
u64 divV(FloatFormat f, const FVal& a, const FVal& b) {
  bool neg = a.neg != b.neg;
  if (a.k == FK::Inf && b.k == FK::Inf) return defaultNaN(f);
  if (a.k == FK::Inf) return infinity(f, neg);
  if (b.k == FK::Inf) return neg ? f.signBit() : 0;
  if (b.m == 0) return defaultNaN(f);
  BigNat ma = BigNat::of(a.m), mb = BigNat::of(b.m);
  u64 r = roundTo(f, neg, ma, mb, a.e - b.e);
  ma.release();
  mb.release();
  return r;
}

// The order of two values that are not NaNs, as extended reals: -1, 0 or 1.
int order(const FVal& a, const FVal& b) {
  if (a.k == FK::Inf && b.k == FK::Inf) return a.neg == b.neg ? 0 : a.neg ? -1 : 1;
  if (a.k == FK::Inf) return a.neg ? -1 : 1;
  if (b.k == FK::Inf) return b.neg ? 1 : -1;
  int sa = a.m == 0 ? 0 : a.neg ? -1 : 1, sb = b.m == 0 ? 0 : b.neg ? -1 : 1;
  if (sa != sb) return sa < sb ? -1 : 1;
  if (sa == 0) return 0;
  BigNat x, y;
  long long k;
  align(a, b, x, y, k);
  int c = BigNat::cmp(x, y);
  x.release();
  y.release();
  return sa > 0 ? c : -c;
}

// The truncated value of a finite value ([conv.fpint]/1): its sign and magnitude, or `big`
// if the magnitude needs more than 64 bits.
void truncate(const FVal& v, bool& neg, u64& mag, bool& big) {
  neg = v.neg;
  big = false;
  mag = 0;
  if (v.m == 0) return;
  if (v.e >= 0) {
    u32 len = 0;
    for (u64 m = v.m; m; m >>= 1) len++;
    if (len + v.e > 64) { big = true; return; }
    mag = v.m << v.e;
  } else {
    mag = -v.e >= 64 ? 0 : v.m >> -v.e;
  }
}

}  // namespace

bool isFiniteFloat(FloatFormat f, u64 x) { return decode(f, x).k == FK::Num; }

// S65 (FloatArith.boundValue): an array new-expression's bound of a floating-point type as [expr.new]/8 judges it before its
// conversion to std::size_t: `neg` for a value less than zero (-0.5 included), `big` for a truncated value beyond 64 bits
// or a positive infinity (the size bullet), else the truncated value in `mag`; false for a NaN ([conv.fpint]/1).
bool boundValueFloat(FloatFormat f, u64 x, bool& neg, bool& big, u64& mag) {
  FVal v = decode(f, x);
  neg = false;
  big = false;
  mag = 0;
  if (v.k == FK::Nan) return false;
  if (v.k == FK::Inf) {
    if (v.neg) neg = true;
    else big = true;
    return true;
  }
  if (v.neg && v.m != 0) {
    neg = true;
    return true;
  }
  bool tneg;
  truncate(v, tneg, mag, big);
  return true;
}

// Negation flips the sign, of zeros, infinities and NaNs too ([expr.unary.op]/8).
u64 negFloat(FloatFormat f, u64 x) { return x ^ f.signBit(); }

bool arithFloat(FloatFormat f, FloatOp op, u64 x, u64 y, u64& out, Undefined& u) {
  // [expr.mul]/4: a zero divisor of either sign, whatever the dividend, even a NaN
  if (op == FloatOp::Div && isZero(f, y)) {
    u = {"[expr.mul]/4", "division by zero"};
    return false;
  }
  FVal a = decode(f, x), b = decode(f, y);
  if (a.k == FK::Nan) { out = quiet(f, x); return true; }
  if (b.k == FK::Nan) { out = quiet(f, y); return true; }
  switch (op) {
    case FloatOp::Add: out = addV(f, a, b); break;
    case FloatOp::Sub: b.neg = !b.neg; out = addV(f, a, b); break;
    case FloatOp::Mul: out = mulV(f, a, b); break;
    case FloatOp::Div: out = divV(f, a, b); break;
  }
  return true;
}

// [expr.rel]/6, [expr.eq]/9: a NaN is unordered, so only != holds.
bool cmpFloat(FloatFormat f, CmpOp op, u64 x, u64 y) {
  FVal a = decode(f, x), b = decode(f, y);
  if (a.k == FK::Nan || b.k == FK::Nan) return op == CmpOp::Ne;
  int o = order(a, b);
  switch (op) {
    case CmpOp::Lt: return o < 0;
    case CmpOp::Gt: return o > 0;
    case CmpOp::Le: return o <= 0;
    case CmpOp::Ge: return o >= 0;
    case CmpOp::Eq: return o == 0;
    case CmpOp::Ne: return o != 0;
  }
  return false;
}

// [conv.fpprom], [conv.double]/2, [expr.static.cast]/9: a finite value beyond the largest
// finite one lies between it and an infinity, so the nearest, ties to even, is a permitted
// choice. A NaN keeps its sign and the leading bits of its payload.
u64 convertFloat(FloatFormat src, FloatFormat dst, u64 x) {
  FVal a = decode(src, x);
  if (a.k == FK::Num) return roundInt(dst, a.neg, a.m, a.e);
  if (a.k == FK::Inf) return infinity(dst, a.neg);
  u64 p = x & ((1ull << src.fracBits()) - 1);
  p = dst.fracBits() >= src.fracBits() ? p << (dst.fracBits() - src.fracBits()) : p >> (src.fracBits() - dst.fracBits());
  return (a.neg ? dst.signBit() : 0) | dst.infBits() | p | dst.quietBit();
}

// [expr.const.core]/2: not constant if all operands are finite and the result is not, if an
// operand is a signaling NaN, or if no operand is a NaN and the result is.
bool floatConstantOk(FloatFormat f, const u64* operands, u32 n, u64 r) {
  bool allFinite = true, anyNaN = false;
  for (u32 i = 0; i < n; i++) {
    if (!isFiniteFloat(f, operands[i])) allFinite = false;
    if (isNaN(f, operands[i])) anyNaN = true;
    if (isSignaling(f, operands[i])) return false;
  }
  if (allFinite && !isFiniteFloat(f, r)) return false;
  return anyNaN || !isNaN(f, r);
}

bool convFloat(const Target& t, Basic to, Basic from, u64 v, u64& out, Undefined& u) {
  if (!isFloating(from)) {
    // [conv.fpint]/2: every integer is in the range; an inexact one rounds to nearest
    bool neg = isSignedBasic(t, from) && (v >> 63);
    out = roundInt(formatOf(t, to), neg, neg ? 0 - v : v, 0);
    return true;
  }
  FloatFormat f = formatOf(t, from);
  if (to == Basic::Bool) { out = !isZero(f, v); return true; }  // [conv.bool]
  if (isFloating(to)) { out = convertFloat(f, formatOf(t, to), v); return true; }
  // [conv.fpint]/1. Policy [I]: an infinity or a NaN has no truncated value that an integer
  // type can represent, so its conversion is undefined too.
  FVal a = decode(f, v);
  if (a.k != FK::Num) {
    u = {"[conv.fpint]/1", "conversion of a non-finite value to an integer type"};
    return false;
  }
  bool neg, big;
  u64 mag;
  truncate(a, neg, mag, big);
  u32 n = bitsOf(t, to);
  bool sg = isSignedBasic(t, to);
  bool fits;
  if (big) fits = false;
  else if (neg && mag != 0) fits = sg && mag - 1 <= (n >= 64 ? ~0ull >> 1 : (1ull << (n - 1)) - 1);
  else fits = mag <= (sg ? (n >= 64 ? ~0ull >> 1 : (1ull << (n - 1)) - 1) : (n >= 64 ? ~0ull : (1ull << n) - 1));
  if (!fits) {
    u = {"[conv.fpint]/1", "the truncated value does not fit the integer type"};
    return false;
  }
  out = neg ? 0 - mag : mag;
  return true;
}

bool intRoundTrips(const Target& t, FloatFormat f, Basic from, u64 v) {
  bool neg = isSignedBasic(t, from) && (v >> 63);
  u64 mag = neg ? 0 - v : v;
  FVal r = decode(f, roundInt(f, neg, mag, 0));
  bool rneg, big;
  u64 rmag;
  truncate(r, rneg, rmag, big);
  return r.k == FK::Num && !big && rmag == mag && (mag == 0 || rneg == neg);
}

}  // namespace lang
