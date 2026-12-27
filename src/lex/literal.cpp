// Mirrors formal/Cxx/Lex/Literal.lean.
#include "literal.h"

namespace lex {

Chars decodeUtf8(Str s) {
  Chars r;
  for (u32 i = 0; i < s.n;) {
    u8 b = static_cast<u8>(s[i]);
    u32 len = b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4;
    u32 cp = len == 1 ? b : b & (0xFFu >> (len + 1));
    for (u32 k = 1; k < len && i + k < s.n; k++) cp = (cp << 6) | (static_cast<u8>(s[i + k]) & 0x3F);
    r.push(cp);
    i += len;
  }
  return r;
}

namespace {

int digitVal(u32 c) {
  if (c >= '0' && c <= '9') return static_cast<int>(c - '0');
  if (c >= 'a' && c <= 'f') return static_cast<int>(c - 'a' + 10);
  if (c >= 'A' && c <= 'F') return static_cast<int>(c - 'A' + 10);
  return -1;
}
bool isDigitIn(u32 base, u32 c) {
  int v = digitVal(c);
  return v >= 0 && static_cast<u32>(v) < base;
}

// A digit sequence in `base` with optional single quotes between digits. Returns the
// number of digits; `i` advances past the sequence.
u32 digitsGo(u32 base, const Chars& cs, u32& i, BigNat& acc) {
  u32 n = 0;
  while (i < cs.n) {
    u32 c = cs[i];
    if (isDigitIn(base, c)) {
      acc.mulSmall(base);
      acc.addSmall(static_cast<u32>(digitVal(c)));
      n++;
      i++;
    } else if (c == '\'' && n > 0 && i + 1 < cs.n && isDigitIn(base, cs[i + 1])) {
      i++;
    } else {
      break;
    }
  }
  return n;
}

bool isIdStart(u32 c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80;
}
bool isIdCont(u32 c) { return isIdStart(c) || (c >= '0' && c <= '9'); }

bool eq(const Chars& cs, u32 from, const char* s) {
  u32 n = static_cast<u32>(strlen(s));
  if (cs.n - from != n) return false;
  for (u32 i = 0; i < n; i++)
    if (cs[from + i] != static_cast<u8>(s[i])) return false;
  return true;
}

enum class Size : u8 { None, L, LL, Z };

bool sizeSuffix(const Chars& cs, u32 from, u32 to, Size& sz) {
  u32 n = to - from;
  auto at = [&](u32 i) { return cs[from + i]; };
  if (n == 0) { sz = Size::None; return true; }
  if (n == 1 && (at(0) == 'l' || at(0) == 'L')) { sz = Size::L; return true; }
  if (n == 2 && ((at(0) == 'l' && at(1) == 'l') || (at(0) == 'L' && at(1) == 'L'))) { sz = Size::LL; return true; }
  if (n == 1 && (at(0) == 'z' || at(0) == 'Z')) { sz = Size::Z; return true; }
  return false;
}

// integer-suffix: (unsigned, size).
bool intSuffix(const Chars& cs, u32 from, bool& uns, Size& sz) {
  u32 n = cs.n - from;
  if (n > 0 && (cs[from] == 'u' || cs[from] == 'U')) {
    uns = true;
    return sizeSuffix(cs, from + 1, cs.n, sz);
  }
  if (n > 0 && (cs[cs.n - 1] == 'u' || cs[cs.n - 1] == 'U')) {
    uns = true;
    return sizeSuffix(cs, from, cs.n - 1, sz) && sz != Size::None;
  }
  uns = false;
  return sizeSuffix(cs, from, cs.n, sz);
}

bool fits(const Target& t, IntType ty, const BigNat& v) {
  return v.fitsBits(t.bits(ty) - (isSigned(ty) ? 1 : 0));
}

// The candidate types of [lex.icon]/3, in order.
u32 intTypes(const Target& t, bool decimal, bool uns, Size sz, IntType* out) {
  using I = IntType;
  u32 n = 0;
  auto add = [&](I a) { out[n++] = a; };
  if (!uns && sz == Size::None) {
    if (decimal) { add(I::Int); add(I::Long); add(I::LLong); }
    else { add(I::Int); add(I::UInt); add(I::Long); add(I::ULong); add(I::LLong); add(I::ULLong); }
  } else if (uns && sz == Size::None) { add(I::UInt); add(I::ULong); add(I::ULLong); }
  else if (!uns && sz == Size::L) {
    if (decimal) { add(I::Long); add(I::LLong); }
    else { add(I::Long); add(I::ULong); add(I::LLong); add(I::ULLong); }
  } else if (uns && sz == Size::L) { add(I::ULong); add(I::ULLong); }
  else if (!uns && sz == Size::LL) {
    add(I::LLong);
    if (!decimal) add(I::ULLong);
  } else if (uns && sz == Size::LL) add(I::ULLong);
  else if (!uns && sz == Size::Z) {
    add(toSigned(t.sizeT));
    if (!decimal) add(t.sizeT);
  } else add(t.sizeT);
  return n;
}

}  // namespace

bool isUdSuffix(const Chars& cs, u32 from) {
  if (from >= cs.n || !isIdStart(cs[from])) return false;
  for (u32 i = from + 1; i < cs.n; i++)
    if (!isIdCont(cs[i])) return false;
  return true;
}

bool intDigits(const Dialect& d, const Chars& cs, BigNat& value, bool& decimal, u32& rest) {
  decimal = false;
  auto prefixed = [&](u32 base) {
    u32 i = 2;
    if (digitsGo(base, cs, i, value) == 0) return false;
    rest = i;
    return true;
  };
  u32 c0 = cs.n > 0 ? cs[0] : 0, c1 = cs.n > 1 ? cs[1] : 0;
  if (c0 == '0' && (c1 == 'x' || c1 == 'X')) return prefixed(16);
  if (c0 == '0' && (c1 == 'b' || c1 == 'B')) return prefixed(2);
  if (c0 == '0' && (c1 == 'o' || c1 == 'O')) return d.noOctalPrefix ? false : prefixed(8);
  if (c0 == '0') {
    // unprefixed-octal-literal: `0`, or `0` with an optional quote and octal digits
    u32 i = 1;
    if (c1 == '\'') i = 2;
    if (digitsGo(8, cs, i, value) > 0) rest = i;
    else rest = 1;
    return true;
  }
  if (c0 >= '0' && c0 <= '9') {
    u32 i = 0;
    digitsGo(10, cs, i, value);
    rest = i;
    decimal = true;
    return true;
  }
  return false;
}

Parse integerLiteral(const Target& t, const Dialect& d, Str text, IntLit& out, const char*& error) {
  Chars cs = decodeUtf8(text);
  BigNat v;
  bool decimal;
  u32 rest;
  bool uns;
  Size sz;
  if (!intDigits(d, cs, v, decimal, rest) || !intSuffix(cs, rest, uns, sz)) {
    free(cs.p);
    v.release();
    return Parse::NotThis;
  }
  free(cs.p);
  // extension: a value of 2^64 or more is reduced modulo 2^64
  if (d.integerTruncates) v.truncate64();
  out.value = v;
  out.zero = false;
  if (d.sizeSuffixSigned && sz == Size::Z && !uns && fits(t, t.sizeT, v)) {
    // nonconforming: the signed type is kept and the value wraps
    out.type = toSigned(t.sizeT);
    return Parse::Ok;
  }
  IntType list[6];
  u32 n = intTypes(t, decimal, uns, sz, list);
  for (u32 i = 0; i < n; i++)
    if (fits(t, list[i], v)) {
      out.type = list[i];
      out.zero = text == Str("0");
      return Parse::Ok;
    }
  bool plain = decimal && !uns && sz != Size::Z;
  if (d.decimalAsInt128 && plain && fits(t, IntType::Int128, v)) {
    out.type = IntType::Int128;  // [lex.icon]/4: a signed extended integer type
    return Parse::Ok;
  }
  if (d.decimalAsUnsigned && plain && fits(t, IntType::ULLong, v)) {
    out.type = IntType::ULLong;  // extension
    return Parse::Ok;
  }
  error = "integer literal fits none of its types";  // [lex.icon]/4
  return Parse::Error;
}

// ---- floating-point literals, [lex.fcon] ---------------------------------------------

bool floatSuffix(const Chars& cs, u32 from, FloatKind& kind) {
  if (from == cs.n) { kind = FloatKind::Double; return true; }
  if (eq(cs, from, "f") || eq(cs, from, "F")) { kind = FloatKind::Float; return true; }
  if (eq(cs, from, "l") || eq(cs, from, "L")) { kind = FloatKind::LongDouble; return true; }
  return false;
}

bool floatValue(const Chars& cs, BigNat& num, BigNat& den, u32& rest) {
  bool hex = cs.n >= 2 && cs[0] == '0' && (cs[1] == 'x' || cs[1] == 'X');
  u32 base = hex ? 16 : 10;
  u32 i = hex ? 2 : 0;
  BigNat mant;
  u32 ni = digitsGo(base, cs, i, mant);
  bool hasDot = false;
  u32 nf = 0;
  if (i < cs.n && cs[i] == '.') {
    hasDot = true;
    i++;
    nf = digitsGo(base, cs, i, mant);  // mant = ip * base^nf + fp
  }
  if (ni == 0 && nf == 0) { mant.release(); return false; }
  // exponent-part or binary-exponent-part
  bool hasExp = false, negExp = false;
  BigNat e;
  u32 after = i;
  if (i < cs.n && (hex ? (cs[i] == 'p' || cs[i] == 'P') : (cs[i] == 'e' || cs[i] == 'E'))) {
    u32 j = i + 1;
    if (j < cs.n && (cs[j] == '+' || cs[j] == '-')) {
      negExp = cs[j] == '-';
      j++;
    }
    u32 k = j;
    if (digitsGo(10, cs, k, e) > 0) {
      hasExp = true;
      after = k;
    }
  }
  den = BigNat::of(1);
  den.mulPow(base, nf);
  if (!hasExp) {
    e.release();
    // a decimal literal needs a period or an exponent; a hexadecimal one needs the exponent
    if (hex || !hasDot) { mant.release(); den.release(); return false; }
    num = mant;
    rest = i;
    return true;
  }
  u64 ev = e.low64();
  e.release();
  num = mant;
  if (negExp) den.mulPow(hex ? 2 : 10, ev);
  else num.mulPow(hex ? 2 : 10, ev);
  rest = after;
  return true;
}

// Whether num / den >= 2^l.
static bool geScaled(const BigNat& num, const BigNat& den, long long l) {
  if (l >= 0) {
    BigNat s = den.shl(static_cast<u64>(l));
    bool r = BigNat::cmp(num, s) >= 0;
    s.release();
    return r;
  }
  BigNat s = num.shl(static_cast<u64>(-l));
  bool r = BigNat::cmp(s, den) >= 0;
  s.release();
  return r;
}

bool roundFloat(FloatFormat f, const BigNat& num, const BigNat& den, u64& bits) {
  if (num.isZero()) { bits = 0; return true; }
  long long p = f.precision;
  long long emin = 1 - static_cast<long long>(f.emax);
  long long l0 = static_cast<long long>(num.bitLength()) - static_cast<long long>(den.bitLength());
  long long e2 = geScaled(num, den, l0) ? l0 : l0 - 1;  // floor(log2(num/den))
  long long ulp = e2 - (p - 1);
  if (emin - (p - 1) > ulp) ulp = emin - (p - 1);
  // q = num / (den * 2^ulp), rounded to nearest, ties to even
  BigNat n = ulp >= 0 ? num.copy() : num.shl(static_cast<u64>(-ulp));
  BigNat dn = ulp >= 0 ? den.shl(static_cast<u64>(ulp)) : den.copy();
  u64 q = 0;
  for (int b = static_cast<int>(p) + 1; b >= 0; b--) {
    BigNat s = dn.shl(static_cast<u64>(b));
    if (BigNat::cmp(n, s) >= 0) {
      n.sub(s);
      q |= 1ull << b;
    }
    s.release();
  }
  BigNat twice = n.shl(1);  // n is now the remainder
  int c = BigNat::cmp(twice, dn);
  twice.release();
  n.release();
  dn.release();
  if (c > 0 || (c == 0 && (q & 1))) q++;
  if (q == (1ull << p)) {
    q = 1ull << (p - 1);
    ulp++;
  }
  if (q >= (1ull << (p - 1)) && ulp + (p - 1) > static_cast<long long>(f.emax)) return false;
  if (q < (1ull << (p - 1))) bits = q;  // zero or subnormal
  else bits = (static_cast<u64>(ulp + (p - 1) + f.emax) << (p - 1)) + (q - (1ull << (p - 1)));
  return true;
}

// ---- characters in character and string literals -------------------------------------

namespace {

struct Elem {
  bool numeric;  // a numeric-escape-sequence: one code unit with this value
  u64 v;         // otherwise a character of the translation character set
  bool conditional = false;  // a conditional-escape-sequence, as the character the implementation gives it
};

// [lex.universal.char]/2: a Unicode scalar value.
bool isScalar(u64 v) { return v <= 0x10FFFF && !(v >= 0xD800 && v <= 0xDFFF); }

// Digits inside braces, as in \x{...}. `i` is at the `{`.
bool braced(u32 base, const Chars& cs, u32& i, u32 end, u64& v) {
  u32 j = i + 1;
  v = 0;
  u32 n = 0;
  while (j < end && isDigitIn(base, cs[j])) {
    v = v * base + static_cast<u32>(digitVal(cs[j]));
    j++;
    n++;
  }
  if (j >= end || cs[j] != '}' || n == 0) return false;
  i = j + 1;
  return true;
}

// One escape sequence; `i` is after the backslash.
const char* escape(const Dialect& d, const Chars& cs, u32& i, u32 end, Elem& e) {
  if (i >= end) return "incomplete escape sequence";
  u32 c = cs[i];
  e.numeric = false;
  e.conditional = false;
  int simple = -1;
  switch (c) {
    case '\'': simple = 0x27; break;
    case '"': simple = 0x22; break;
    case '?': simple = 0x3f; break;
    case '\\': simple = 0x5c; break;
    case 'a': simple = 7; break;
    case 'b': simple = 8; break;
    case 'f': simple = 12; break;
    case 'n': simple = 10; break;
    case 'r': simple = 13; break;
    case 't': simple = 9; break;
    case 'v': simple = 11; break;
    default: break;
  }
  if (simple >= 0) {
    e.v = static_cast<u64>(simple);
    i++;
    return nullptr;
  }
  auto ucn = [&](bool good, u64 v) -> const char* {
    if (!good) return "malformed universal-character-name";
    if (!isScalar(v)) return "universal-character-name is not a Unicode scalar value";
    e.v = v;
    return nullptr;
  };
  auto hexN = [&](u32 n, u64& v) {
    v = 0;
    if (i + n > end) return false;
    for (u32 k = 0; k < n; k++) {
      if (!isDigitIn(16, cs[i + k])) return false;
      v = v * 16 + static_cast<u32>(digitVal(cs[i + k]));
    }
    i += n;
    return true;
  };
  if (isDigitIn(8, c)) {
    // octal-escape-sequence: one to three digits
    u64 v = 0;
    u32 n = 0;
    while (n < 3 && i < end && isDigitIn(8, cs[i])) {
      v = v * 8 + static_cast<u32>(digitVal(cs[i]));
      i++;
      n++;
    }
    e.numeric = true;
    e.v = v;
    return nullptr;
  }
  if (c == 'o') {
    i++;
    e.numeric = true;
    if (i >= end || cs[i] != '{' || !braced(8, cs, i, end, e.v)) return "malformed octal escape sequence";
    return nullptr;
  }
  if (c == 'x') {
    i++;
    e.numeric = true;
    if (i < end && cs[i] == '{')
      return braced(16, cs, i, end, e.v) ? nullptr : "malformed hexadecimal escape sequence";
    u64 v = 0;
    u32 n = 0;
    while (i < end && isDigitIn(16, cs[i])) {
      v = v * 16 + static_cast<u32>(digitVal(cs[i]));
      i++;
      n++;
    }
    if (n == 0) return "malformed hexadecimal escape sequence";
    e.v = v;
    return nullptr;
  }
  if (c == 'u') {
    i++;
    u64 v;
    if (i < end && cs[i] == '{') return ucn(braced(16, cs, i, end, v), v);
    bool good = hexN(4, v);
    return ucn(good, v);
  }
  if (c == 'U') {
    i++;
    u64 v;
    bool good = hexN(8, v);
    return ucn(good, v);
  }
  if (c == 'N') return "named universal characters are not in the reference yet";
  if (d.unknownEscape) {
    // conditional-escape-sequence: conditionally-supported, implementation-defined value
    e.v = (d.escapeE && c == 'e') ? 27 : c;
    e.conditional = true;
    i++;
    return nullptr;
  }
  return "unknown escape sequence";
}

// The c-chars or s-chars of a literal body.
const char* elems(const Dialect& d, const Chars& cs, u32 from, u32 to, Vec<Elem>& out) {
  for (u32 i = from; i < to;) {
    if (cs[i] == '\\') {
      i++;
      Elem e;
      if (const char* err = escape(d, cs, i, to, e)) return err;
      out.push(e);
    } else {
      out.push(Elem{false, cs[i]});
      i++;
    }
  }
  return nullptr;
}

enum class Encoding : u8 { Utf8, Utf16, Utf32 };

u32 encode(Encoding enc, u64 cp, u64* out) {
  if (enc == Encoding::Utf32) { out[0] = cp; return 1; }
  if (enc == Encoding::Utf16) {
    if (cp < 0x10000) { out[0] = cp; return 1; }
    u64 v = cp - 0x10000;
    out[0] = 0xD800 + v / 0x400;
    out[1] = 0xDC00 + v % 0x400;
    return 2;
  }
  if (cp < 0x80) { out[0] = cp; return 1; }
  if (cp < 0x800) { out[0] = 0xC0 + cp / 0x40; out[1] = 0x80 + cp % 0x40; return 2; }
  if (cp < 0x10000) {
    out[0] = 0xE0 + cp / 0x1000;
    out[1] = 0x80 + cp / 0x40 % 0x40;
    out[2] = 0x80 + cp % 0x40;
    return 3;
  }
  out[0] = 0xF0 + cp / 0x40000;
  out[1] = 0x80 + cp / 0x1000 % 0x40;
  out[2] = 0x80 + cp / 0x40 % 0x40;
  out[3] = 0x80 + cp % 0x40;
  return 4;
}

// Policy: the ordinary literal encoding is UTF-8 and the wide literal encoding is UTF-32.
Encoding encodingOf(CharKind k) {
  switch (k) {
    case CharKind::Ordinary: case CharKind::Utf8: return Encoding::Utf8;
    case CharKind::Utf16: return Encoding::Utf16;
    default: return Encoding::Utf32;
  }
}

void unitOf(const Target& t, CharKind k, u32& bits, bool& sgn) {
  switch (k) {
    case CharKind::Ordinary: bits = 8; sgn = t.charSigned; break;
    case CharKind::Wide: bits = t.wcharBits; sgn = t.wcharSigned; break;
    case CharKind::Utf8: bits = 8; sgn = false; break;
    case CharKind::Utf16: bits = 16; sgn = false; break;
    case CharKind::Utf32: bits = 32; sgn = false; break;
  }
}

// The code unit a numeric escape contributes ([lex.ccon]/3.2, [lex.string]/10.2).
bool numericUnit(const Target& t, const Dialect& d, CharKind k, u64 v, u64& unit) {
  u32 bits;
  bool sgn;
  unitOf(t, k, bits, sgn);
  u64 full = 1ull << bits;
  u64 maxT = sgn ? full >> 1 : full;
  if (v < maxT || ((k == CharKind::Ordinary || k == CharKind::Wide) && v < full)) {
    unit = v;
    return true;
  }
  if (d.escapeOutOfRange) {  // extension
    unit = v % full;
    return true;
  }
  return false;
}

long long unitValue(const Target& t, CharKind k, u64 u) {
  u32 bits;
  bool sgn;
  unitOf(t, k, bits, sgn);
  if (sgn && u >= (1ull << (bits - 1))) return static_cast<long long>(u) - static_cast<long long>(1ull << bits);
  return static_cast<long long>(u);
}

bool kindOfPrefix(const Chars& cs, u32 n, CharKind& k) {
  if (n == 0) { k = CharKind::Ordinary; return true; }
  if (n == 1 && cs[0] == 'L') { k = CharKind::Wide; return true; }
  if (n == 2 && cs[0] == 'u' && cs[1] == '8') { k = CharKind::Utf8; return true; }
  if (n == 1 && cs[0] == 'u') { k = CharKind::Utf16; return true; }
  if (n == 1 && cs[0] == 'U') { k = CharKind::Utf32; return true; }
  return false;
}

struct Split {
  u32 prefixLen;        // without a raw string's R
  bool raw;
  u32 bodyFrom, bodyTo;
  u32 suffixFrom;
};

// Split a character or string literal into prefix, body and ud-suffix.
bool splitQuoted(u32 q, const Chars& cs, Split& s) {
  u32 i = 0;
  while (i < cs.n && cs[i] != q) i++;
  if (i >= cs.n) return false;
  s.raw = q == '"' && i > 0 && cs[i - 1] == 'R';
  s.prefixLen = s.raw ? i - 1 : i;
  u32 a = i + 1;
  if (s.raw) {
    // R"delim( ... )delim"
    u32 dEnd = a;
    while (dEnd < cs.n && cs[dEnd] != '(') dEnd++;
    if (dEnd >= cs.n) return false;
    u32 dlen = dEnd - a;
    for (u32 j = dEnd + 1; j + dlen + 2 <= cs.n; j++) {
      if (cs[j] != ')' || cs[j + 1 + dlen] != '"') continue;
      bool same = true;
      for (u32 k = 0; k < dlen && same; k++) same = cs[j + 1 + k] == cs[a + k];
      if (same) {
        s.bodyFrom = dEnd + 1;
        s.bodyTo = j;
        s.suffixFrom = j + dlen + 2;
        return true;
      }
    }
    return false;
  }
  for (u32 j = a; j < cs.n; j++) {
    if (cs[j] == '\\' && j + 1 < cs.n) { j++; continue; }
    if (cs[j] == q) {
      s.bodyFrom = a;
      s.bodyTo = j;
      s.suffixFrom = j + 1;
      return true;
    }
  }
  return false;
}

// Byte offset in `text` of code point index `idx`.
u32 byteOffset(Str text, u32 idx) {
  u32 i = 0;
  for (u32 k = 0; k < idx && i < text.n; k++) {
    u8 b = static_cast<u8>(text[i]);
    i += b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4;
  }
  return i;
}

}  // namespace

const char* typeName(CharKind k) {
  switch (k) {
    case CharKind::Ordinary: return "char";
    case CharKind::Wide: return "wchar_t";
    case CharKind::Utf8: return "char8_t";
    case CharKind::Utf16: return "char16_t";
    case CharKind::Utf32: return "char32_t";
  }
  return "?";
}

const char* charLiteral(const Target& t, const Dialect& d, Str text, CharLit& out, Str& suffix) {
  Chars cs = decodeUtf8(text);
  Split s;
  CharKind kind;
  const char* err = nullptr;
  Vec<Elem> es;
  if (!splitQuoted('\'', cs, s) || !kindOfPrefix(cs, s.prefixLen, kind) ||
      (s.suffixFrom < cs.n && !isUdSuffix(cs, s.suffixFrom)))
    err = "malformed character literal";
  if (!err) err = elems(d, cs, s.bodyFrom, s.bodyTo, es);
  if (!err) {
    u32 off = byteOffset(text, s.suffixFrom);
    suffix = Str(text.p + off, text.n - off);
    out.multi = false;
    out.kind = kind;
    if (es.n == 0) {
      err = "empty character literal";
    } else if (es.n == 1 && !es[0].numeric) {
      // [lex.ccon]/3.1: the code unit value, if the character is a single code unit
      u64 units[4];
      if (encode(encodingOf(kind), es[0].v, units) != 1) err = "character literal is not a single code unit";
      else out.value = unitValue(t, kind, units[0]);
    } else if (es.n == 1) {
      u64 u;
      if (!numericUnit(t, d, kind, es[0].v, u)) err = "escape sequence out of range";
      else out.value = unitValue(t, kind, u);
    } else if (kind != CharKind::Ordinary) {
      err = "a multicharacter literal cannot have an encoding prefix";
    } else if (!d.multicharLiteral) {
      err = "multicharacter literals are not supported";  // [lex.ccon]/1
    } else {
      u64 v = 0;
      for (u32 i = 0; i < es.n && !err; i++) {
        u64 u = es[i].v;
        if (es[i].numeric) {
          if (!numericUnit(t, d, CharKind::Ordinary, es[i].v, u)) err = "escape sequence out of range";
        } else if (u >= 0x80) {
          err = "multicharacter literal with a non-encodable character";
        }
        v = (v * 256 + u) & ((1ull << t.intBits) - 1);
      }
      out.multi = true;
      out.value = v >= (1ull << (t.intBits - 1)) ? static_cast<long long>(v) - static_cast<long long>(1ull << t.intBits)
                                                 : static_cast<long long>(v);
    }
  }
  free(es.p);
  free(cs.p);
  return err;
}

const char* stringLiteral(const Target& t, const Dialect& d, const Str* texts, u32 n, StrLit& out,
                          Str& suffix, Arena& arena) {
  const char* err = nullptr;
  bool havePrefix = false, haveSuffix = false;
  CharKind kind = CharKind::Ordinary;
  suffix = Str("", 0);
  // first pass: [lex.string]/7 at most one unique encoding-prefix; [lex.ext]/8 one ud-suffix
  for (u32 p = 0; p < n && !err; p++) {
    Chars cs = decodeUtf8(texts[p]);
    Split s;
    CharKind k;
    if (!splitQuoted('"', cs, s) || !kindOfPrefix(cs, s.prefixLen, k)) {
      err = "malformed string literal";
    } else {
      if (s.prefixLen > 0) {
        if (havePrefix && k != kind) err = "adjacent string literals with different encoding prefixes";
        havePrefix = true;
        kind = k;
      }
      if (!err && s.suffixFrom < cs.n) {
        u32 off = byteOffset(texts[p], s.suffixFrom);
        Str suf(texts[p].p + off, texts[p].n - off);
        if (!isUdSuffix(cs, s.suffixFrom)) err = "malformed string literal";
        else if (haveSuffix && !(suf == suffix)) err = "adjacent string literals with different ud-suffixes";
        haveSuffix = true;
        suffix = arena.copy(suf.p, suf.n);
      }
    }
    free(cs.p);
  }
  out.kind = kind;
  for (u32 p = 0; p < n && !err; p++) {
    Chars cs = decodeUtf8(texts[p]);
    Split s;
    splitQuoted('"', cs, s);
    Vec<Elem> es;
    if (s.raw) {
      for (u32 i = s.bodyFrom; i < s.bodyTo; i++) es.push(Elem{false, cs[i]});
    } else {
      err = elems(d, cs, s.bodyFrom, s.bodyTo, es);
    }
    for (u32 i = 0; i < es.n && !err; i++) {
      if (es[i].numeric || es[i].conditional) out.escapes = true;
      if (es[i].numeric) {
        u64 u;
        if (!numericUnit(t, d, kind, es[i].v, u)) err = "escape sequence out of range";
        else out.units.push(u);
      } else {
        u64 units[4];
        u32 c = encode(encodingOf(kind), es[i].v, units);
        for (u32 k = 0; k < c; k++) out.units.push(units[k]);
      }
    }
    free(es.p);
    free(cs.p);
  }
  if (!err) out.units.push(0);
  return err;
}

}  // namespace lex
