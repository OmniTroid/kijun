// Mirrors formal/Cxx/Sema/IntArith.lean.
#include "lang.h"

namespace lang {

// The bits of a value as a value of type `to`: the unique value congruent modulo 2^N
// ([conv.integral]/3), or [conv.bool].
u64 convertBits(const Target& t, Basic to, u64 v) {
  if (to == Basic::Bool) return v != 0;
  u32 n = bitsOf(t, to);
  if (n >= 64) return v;
  u64 mask = (1ull << n) - 1;
  u64 r = v & mask;
  if (isSignedBasic(t, to) && (r >> (n - 1))) r |= ~mask;
  return r;
}

namespace {
bool neg(u64 x) { return (x >> 63) != 0; }
// Whether a mathematical result, given as 64-bit bits with an overflow flag for the 64-bit
// computation, is representable in the signed type.
bool fitsSigned(const Target& t, Basic ty, u64 r, bool overflow64) {
  return !overflow64 && convertBits(t, ty, r) == r;
}
}  // namespace

// [expr.pre]/4: a result that is not mathematically defined or not representable is
// undefined; unsigned arithmetic is modular ([basic.fundamental]/2).
bool arithInt(const Target& t, IntOp op, Basic ty, u64 a, u64 b, u64& out, Undefined& u) {
  bool sg = isSignedBasic(t, ty);
  switch (op) {
    case IntOp::Band: out = convertBits(t, ty, a & b); return true;
    case IntOp::Bor: out = convertBits(t, ty, a | b); return true;
    case IntOp::Bxor: out = convertBits(t, ty, a ^ b); return true;
    case IntOp::Add: case IntOp::Sub: case IntOp::Mul: {
      u64 r;
      bool ov = false;
      if (op == IntOp::Add) {
        r = a + b;
        ov = neg(a) == neg(b) && neg(r) != neg(a);
      } else if (op == IntOp::Sub) {
        r = a - b;
        ov = neg(a) != neg(b) && neg(r) != neg(a);
      } else {
        r = a * b;
        u64 ax = neg(a) ? 0 - a : a, ay = neg(b) ? 0 - b : b;
        bool big = ax != 0 && ay > 0xffffffffffffffffull / ax;
        u64 mag = ax * ay;
        ov = big || (neg(a) != neg(b) ? mag > 0x8000000000000000ull : mag > 0x7fffffffffffffffull);
      }
      if (!sg) { out = convertBits(t, ty, r); return true; }
      if (!fitsSigned(t, ty, r, ov)) { u = {"[expr.pre]/4", "signed integer overflow"}; return false; }
      out = r;
      return true;
    }
    case IntOp::Div: case IntOp::Rem: {
      bool div = op == IntOp::Div;
      if (b == 0) { u = {"[expr.mul]/4", div ? "division by zero" : "remainder by zero"}; return false; }
      if (!sg) {
        out = convertBits(t, ty, div ? a / b : a % b);
        return true;
      }
      u64 ax = neg(a) ? 0 - a : a, ay = neg(b) ? 0 - b : b;
      u64 q = ax / ay;
      u64 quot = neg(a) != neg(b) ? 0 - q : q;
      // the quotient of the most negative value by -1 is not representable
      bool ov = neg(a) == neg(b) && neg(quot);
      if (!fitsSigned(t, ty, quot, ov)) {
        u = {div ? "[expr.pre]/4" : "[expr.mul]/4", "signed integer overflow"};
        return false;
      }
      if (div) out = quot;
      else {
        u64 m = ax % ay;
        out = neg(a) ? 0 - m : m;
      }
      return true;
    }
  }
  return false;
}

// Unary minus, [expr.unary.op]/8 with [expr.pre]/4.
bool negInt(const Target& t, Basic ty, u64 v, u64& out, Undefined& u) {
  u64 r = 0 - v;
  if (!isSignedBasic(t, ty)) { out = convertBits(t, ty, r); return true; }
  if (!fitsSigned(t, ty, r, v == 0x8000000000000000ull)) {
    u = {"[expr.pre]/4", "signed integer overflow"};
    return false;
  }
  out = r;
  return true;
}

// Shifts, [expr.shift]: the count must be in range; a left shift is modulo 2^N.
bool shiftInt(const Target& t, bool left, Basic ty, Basic countTy, u64 x, u64 y, u64& out, Undefined& u) {
  bool negCount = isSignedBasic(t, countTy) && (y >> 63);
  if (negCount || y >= bitsOf(t, ty)) { u = {"[expr.shift]/1", "shift count out of range"}; return false; }
  if (left) out = convertBits(t, ty, x << y);
  else if (isSignedBasic(t, ty) && (x >> 63)) out = y == 0 ? x : ((x >> y) | (~0ull << (64 - y)));
  else out = x >> y;
  return true;
}

bool enumConvert(const Target& t, const TExpr& x, u64 v, u64& out) {
  if (x.flag) {
    bool negative = isSignedBasic(t, x.basic2) && (v >> 63);
    long long lo = static_cast<long long>(x.value);
    if (negative ? !(lo < 0 && static_cast<long long>(v) >= lo) : v > x.value2) return false;
  }
  out = convertBits(t, x.basic, v);
  return true;
}

bool cmpInt(const Target& t, CmpOp op, Basic ty, u64 a, u64 b) {
  if (isSignedBasic(t, ty)) {
    long long x = static_cast<long long>(a), y = static_cast<long long>(b);
    switch (op) {
      case CmpOp::Lt: return x < y;
      case CmpOp::Gt: return x > y;
      case CmpOp::Le: return x <= y;
      case CmpOp::Ge: return x >= y;
      case CmpOp::Eq: return x == y;
      case CmpOp::Ne: return x != y;
    }
  }
  switch (op) {
    case CmpOp::Lt: return a < b;
    case CmpOp::Gt: return a > b;
    case CmpOp::Le: return a <= b;
    case CmpOp::Ge: return a >= b;
    case CmpOp::Eq: return a == b;
    case CmpOp::Ne: return a != b;
  }
  return false;
}

}  // namespace lang
