#pragma once
#include "support/base.h"

// Mirrors formal/Cxx/Target.lean: implementation-defined properties of the target.
enum class IntType : u8 { Int, UInt, Long, ULong, LLong, ULLong, Int128 };

inline bool isSigned(IntType t) {
  return t == IntType::Int || t == IntType::Long || t == IntType::LLong || t == IntType::Int128;
}
inline const char* spelling(IntType t) {
  switch (t) {
    case IntType::Int: return "int";
    case IntType::UInt: return "unsigned int";
    case IntType::Long: return "long";
    case IntType::ULong: return "unsigned long";
    case IntType::LLong: return "long long";
    case IntType::ULLong: return "unsigned long long";
    case IntType::Int128: return "__int128";
  }
  return "?";
}
inline IntType toSigned(IntType t) {
  switch (t) {
    case IntType::UInt: return IntType::Int;
    case IntType::ULong: return IntType::Long;
    case IntType::ULLong: return IntType::LLong;
    default: return t;
  }
}

// Binary interchange format parameters.
struct FloatFormat {
  u32 precision, emax;
  bool operator==(FloatFormat o) const { return precision == o.precision && emax == o.emax; }
  // Bits of the biased exponent field (emax = 2^(w-1) - 1) and of the trailing significand.
  u32 expBits() const {
    u32 n = 0;
    for (u64 v = static_cast<u64>(emax) + 1; v > 1; v >>= 1) n++;
    return n + 1;
  }
  u32 fracBits() const { return precision - 1; }
  // Width of an encoding: sign, exponent and trailing significand. The machine holds
  // encodings in 64 bits, so only formats up to binary64 are supported in C++.
  u32 width() const { return 1 + expBits() + fracBits(); }
  u64 signBit() const { return 1ull << (expBits() + fracBits()); }
  // The encoding of positive infinity, and the quiet bit of a NaN's trailing significand.
  u64 infBits() const { return ((1ull << expBits()) - 1) << fracBits(); }
  u64 quietBit() const { return 1ull << (fracBits() - 1); }
};
inline constexpr FloatFormat kBinary32{24, 127};
inline constexpr FloatFormat kBinary64{53, 1023};

struct Target {
  u32 intBits = 32, longBits = 64, llongBits = 64;
  IntType sizeT = IntType::ULong;
  bool charSigned = true;
  u32 wcharBits = 32;
  bool wcharSigned = true;
  // Policy: long double has the format of double (as on arm64 Darwin).
  FloatFormat longDouble = kBinary64;
  // S80, policy (DESIGN.md components 1 and 9; [intro.memory]/1 fixes no byte order): the bytes of an object representation
  // are little-endian, byte 0 the least significant (x86-64 Linux and arm64 Darwin; Target.lean's littleEndian, repr.h).
  bool littleEndian = true;

  u32 bits(IntType t) const {
    switch (t) {
      case IntType::Int: case IntType::UInt: return intBits;
      case IntType::Long: case IntType::ULong: return longBits;
      case IntType::LLong: case IntType::ULLong: return llongBits;
      case IntType::Int128: return 128;
    }
    return 0;
  }
};
