#pragma once
#include "../dialect.h"
#include "../support/bignat.h"
#include "../target.h"

// Mirrors formal/Cxx/Lex/Literal.lean: the kinds, types and values of literals.
// [lex.icon], [lex.ccon], [lex.fcon], [lex.string], [lex.ext]
namespace lex {

using Chars = Vec<u32>;  // code points

Chars decodeUtf8(Str s);

struct IntLit {
  BigNat value;
  IntType type;
  bool zero = false;   // spelled `0`: the terminal of a pure-specifier ([class.mem.general]/1)
};
enum class Parse : u8 { NotThis, Error, Ok };

// An integer-literal with a standard suffix. `error` is set on Parse::Error.
Parse integerLiteral(const Target& t, const Dialect& d, Str text, IntLit& out, const char*& error);

// The digits of an integer-literal: value, whether decimal, index of the rest. False if none.
bool intDigits(const Dialect& d, const Chars& cs, BigNat& value, bool& decimal, u32& rest);

enum class FloatKind : u8 { Float, Double, LongDouble };
struct FloatLit {
  FloatKind kind;
  BigNat num, den;  // the scaled value, exactly
};
// The exact value of a floating-point-literal and the index of the rest. False if none.
bool floatValue(const Chars& cs, BigNat& num, BigNat& den, u32& rest);
bool floatSuffix(const Chars& cs, u32 from, FloatKind& kind);
// Rounds num/den to nearest, ties to even. False if out of range. On success `bits` is
// the bit pattern in the format.
bool roundFloat(FloatFormat f, const BigNat& num, const BigNat& den, u64& bits);

bool isUdSuffix(const Chars& cs, u32 from);

enum class CharKind : u8 { Ordinary, Wide, Utf8, Utf16, Utf32 };
const char* typeName(CharKind k);

struct CharLit {
  bool multi;     // a multicharacter literal, whose type is int
  CharKind kind;
  long long value;
};
// [lex.ccon]. On success `suffix` is the index in the decoded text where the ud-suffix
// starts (its length if none). Returns an error message or null.
const char* charLiteral(const Target& t, const Dialect& d, Str text, CharLit& out, Str& suffix);

struct StrLit {
  CharKind kind;
  Vec<u64> units;  // code units as bit patterns, with the terminating null
  // It contains a numeric-escape-sequence or a conditional-escape-sequence, which an unevaluated-string does
  // not ([lex.string.uneval]/2; StrLit.escapes in Literal.lean).
  bool escapes = false;
};
// Phase 5 and [lex.string]/7 to /10 for a run of adjacent string-literals.
const char* stringLiteral(const Target& t, const Dialect& d, const Str* texts, u32 n, StrLit& out,
                          Str& suffix, Arena& arena);

}  // namespace lex
