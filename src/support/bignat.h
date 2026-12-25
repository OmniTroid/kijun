#pragma once
#include "base.h"

// Natural numbers of any size, for exact literal values. Little-endian 32-bit limbs with
// no leading zero limb.
struct BigNat {
  Vec<u32> d;

  static BigNat of(u64 v) {
    BigNat r;
    if (v) r.d.push(static_cast<u32>(v));
    if (v >> 32) r.d.push(static_cast<u32>(v >> 32));
    return r;
  }
  BigNat copy() const {
    BigNat r;
    for (u32 i = 0; i < d.n; i++) r.d.push(d[i]);
    return r;
  }
  void release() { free(d.p); d = Vec<u32>(); }
  bool isZero() const { return d.n == 0; }
  u32 bitLength() const {
    if (d.n == 0) return 0;
    u32 top = d[d.n - 1], bits = 0;
    while (top) { bits++; top >>= 1; }
    return (d.n - 1) * 32 + bits;
  }
  bool fitsBits(u32 bits) const { return bitLength() <= bits; }
  u64 low64() const { return (d.n > 0 ? d[0] : 0) | (static_cast<u64>(d.n > 1 ? d[1] : 0) << 32); }
  void trim() { while (d.n && d[d.n - 1] == 0) d.n--; }
  void truncate64() { if (d.n > 2) d.n = 2; trim(); }

  void mulSmall(u32 m) {
    u64 carry = 0;
    for (u32 i = 0; i < d.n; i++) {
      u64 v = static_cast<u64>(d[i]) * m + carry;
      d[i] = static_cast<u32>(v);
      carry = v >> 32;
    }
    if (carry) d.push(static_cast<u32>(carry));
    trim();
  }
  void addSmall(u32 a) {
    u64 carry = a;
    for (u32 i = 0; i < d.n && carry; i++) {
      u64 v = static_cast<u64>(d[i]) + carry;
      d[i] = static_cast<u32>(v);
      carry = v >> 32;
    }
    if (carry) d.push(static_cast<u32>(carry));
  }
  void mulPow(u32 base, u64 exp) {
    for (u64 i = 0; i < exp; i++) mulSmall(base);
  }
  // Divides by `m` in place and returns the remainder.
  u32 divSmall(u32 m) {
    u64 rem = 0;
    for (u32 i = d.n; i > 0; i--) {
      u64 v = (rem << 32) | d[i - 1];
      d[i - 1] = static_cast<u32>(v / m);
      rem = v % m;
    }
    trim();
    return static_cast<u32>(rem);
  }
  BigNat shl(u64 bits) const {
    BigNat r;
    if (d.n == 0) return r;
    u32 limbs = static_cast<u32>(bits / 32), sh = static_cast<u32>(bits % 32);
    for (u32 i = 0; i < limbs; i++) r.d.push(0);
    u32 carry = 0;
    for (u32 i = 0; i < d.n; i++) {
      r.d.push(sh ? ((d[i] << sh) | carry) : d[i]);
      carry = sh ? d[i] >> (32 - sh) : 0;
    }
    if (carry) r.d.push(carry);
    return r;
  }
  // *this += b.
  void add(const BigNat& b) {
    u64 carry = 0;
    for (u32 i = 0; i < b.d.n || carry; i++) {
      if (i == d.n) d.push(0);
      u64 v = static_cast<u64>(d[i]) + (i < b.d.n ? b.d[i] : 0) + carry;
      d[i] = static_cast<u32>(v);
      carry = v >> 32;
    }
  }
  static BigNat mul(const BigNat& a, const BigNat& b) {
    BigNat r;
    if (a.d.n == 0 || b.d.n == 0) return r;
    for (u32 i = 0; i < a.d.n + b.d.n; i++) r.d.push(0);
    for (u32 i = 0; i < a.d.n; i++) {
      u64 carry = 0;
      for (u32 j = 0; j < b.d.n; j++) {
        u64 v = static_cast<u64>(a.d[i]) * b.d[j] + r.d[i + j] + carry;
        r.d[i + j] = static_cast<u32>(v);
        carry = v >> 32;
      }
      for (u32 k = i + b.d.n; carry; k++) {
        u64 v = static_cast<u64>(r.d[k]) + carry;
        r.d[k] = static_cast<u32>(v);
        carry = v >> 32;
      }
    }
    r.trim();
    return r;
  }
  static int cmp(const BigNat& a, const BigNat& b) {
    if (a.d.n != b.d.n) return a.d.n < b.d.n ? -1 : 1;
    for (u32 i = a.d.n; i > 0; i--)
      if (a.d[i - 1] != b.d[i - 1]) return a.d[i - 1] < b.d[i - 1] ? -1 : 1;
    return 0;
  }
  // *this -= b, requiring *this >= b.
  void sub(const BigNat& b) {
    u64 borrow = 0;
    for (u32 i = 0; i < d.n; i++) {
      u64 bi = (i < b.d.n ? b.d[i] : 0) + borrow;
      borrow = d[i] < bi;
      d[i] = static_cast<u32>(d[i] - bi);
    }
    trim();
  }
};
