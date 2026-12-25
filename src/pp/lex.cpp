// Mirrors formal/Cxx/PP/Lex.lean.
#include "lex.h"

namespace pp {
namespace {

bool isHSpace(char c) { return c == ' ' || c == '\t' || c == '\v' || c == '\f'; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
// [lex.name]. Interpretation: bytes of non-ASCII characters are accepted; the XID
// tables are not checked yet.
bool isIdStartBase(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || static_cast<u8>(c) >= 0x80;
}

// [lex.operators], longest first.
const char* const kPuncts[] = {
    "%:%:", "<=>", "->*", "...", "<<=", ">>=", "##", "%:", "[:", ":]", "<%", "%>", "<:",
    ":>",   "::",  ".*",  "->",  "^^",  "+=",  "-=", "*=", "/=", "%=", "^=", "&=", "|=",
    "==",   "!=",  "<=",  ">=",  "&&",  "||",  "<<", ">>", "++", "--", "#",  "{",  "}",
    "[",    "]",   "(",   ")",   ";",   ":",   "?",  ".",  "~",  "!",  "+",  "-",  "*",
    "/",    "%",   "^",   "&",   "|",   "=",   "<",  ">",  ","};

// Alternative tokens spelled like identifiers. They are not identifiers. [lex.digraph]
const char* const kAlt[] = {"and",    "or",    "xor",    "not",   "bitand", "bitor",
                            "compl",  "and_eq", "or_eq", "xor_eq", "not_eq"};
const char* const kStrPrefixes[] = {"u8", "u", "U", "L"};
const char* const kRawPrefixes[] = {"u8R", "uR", "UR", "LR", "R"};

template <u32 N>
bool oneOf(Str s, const char* const (&list)[N]) {
  for (const char* e : list)
    if (s == Str(e)) return true;
  return false;
}

// Well-formed UTF-8 per the Unicode Standard: no overlong forms, no surrogates,
// nothing above U+10FFFF. [lex.phases]/1, phase 1
bool wellFormedUtf8(Str s) {
  for (u32 i = 0; i < s.n;) {
    u8 b = static_cast<u8>(s[i]);
    u32 len;
    u8 lo = 0x80, hi = 0xBF;
    if (b < 0x80) { i++; continue; }
    else if (b >= 0xC2 && b <= 0xDF) len = 2;
    else if (b == 0xE0) { len = 3; lo = 0xA0; }
    else if (b == 0xED) { len = 3; hi = 0x9F; }
    else if (b >= 0xE1 && b <= 0xEF) len = 3;
    else if (b == 0xF0) { len = 4; lo = 0x90; }
    else if (b >= 0xF1 && b <= 0xF3) len = 4;
    else if (b == 0xF4) { len = 4; hi = 0x8F; }
    else return false;
    if (i + len > s.n) return false;
    u8 c1 = static_cast<u8>(s[i + 1]);
    if (c1 < lo || c1 > hi) return false;
    for (u32 k = 2; k < len; k++) {
      u8 ck = static_cast<u8>(s[i + k]);
      if (ck < 0x80 || ck > 0xBF) return false;
    }
    i += len;
  }
  return true;
}

// Where a header-name may be formed. [lex.pptoken]/5, last bullet
enum class HState : u8 { LineStart, AfterHash, HeaderOK, None };

struct Lexer {
  Arena& arena;
  LexResult& out;
  const Dialect& dialect;
  Lexer(const Dialect& d, Arena& a, LexResult& r) : arena(a), out(r), dialect(d) {}

  bool isIdStart(char ch) const {
    return isIdStartBase(ch) || (dialect.dollarInIdentifier && ch == '$');
  }
  bool isIdCont(char ch) const { return isIdStart(ch) || isDigit(ch); }
  // After phase 1: every CR LF pair and every lone CR is one new-line.
  Vec<char> p1;
  // After phase 2: characters, their physical lines, and their positions in p1
  // (a raw string literal reverts line splices, [lex.pptoken]/5).
  Vec<char> c;
  Vec<u32> line;
  Vec<u32> pos;

  bool ws = false, nl = true;
  HState hs = HState::LineStart;
  u32 hasInclude = 0;  // 1 after __has_include, 2 after its '('

  char at(u32 i) const { return i < c.n ? c[i] : '\0'; }
  bool in(u32 i) const { return i < c.n; }

  void phase1(Str src) {
    u32 i = 0;
    // A leading byte order mark is deleted ([lex.phases]/1, phase 2).
    if (src.n >= 3 && static_cast<u8>(src[0]) == 0xEF && static_cast<u8>(src[1]) == 0xBB &&
        static_cast<u8>(src[2]) == 0xBF)
      i = 3;
    for (; i < src.n; i++) {
      if (src[i] == '\r') {
        p1.push('\n');
        if (i + 1 < src.n && src[i + 1] == '\n') i++;
      } else {
        p1.push(src[i]);
      }
    }
  }

  // Phase 2: delete each backslash followed by optional whitespace and a new-line.
  void phase2() {
    u32 ln = 1;
    for (u32 i = 0; i < p1.n;) {
      if (p1[i] == '\\') {
        u32 j = i + 1;
        while (j < p1.n && isHSpace(p1[j])) j++;
        if (j < p1.n && p1[j] == '\n') {
          i = j + 1;
          ln++;
          continue;
        }
      }
      c.push(p1[i]);
      line.push(ln);
      pos.push(i);
      if (p1[i] == '\n') ln++;
      i++;
    }
  }

  bool fail(const char* msg, u32 i) {
    out.ok = false;
    out.error = msg;
    out.errorLine = line[i];
    return false;
  }

  void emit(Kind k, u32 first, const char* text, u32 len) {
    Token t{k, ws, nl, line[first], arena.copy(text, len), 0, false};
    HState nh = HState::None;
    if (hs == HState::LineStart && t.isHash())
      nh = HState::AfterHash;
    else if (hs == HState::AfterHash &&
             (t.is(Kind::Ident, "include") || t.is(Kind::Ident, "embed") ||
              t.is(Kind::Ident, "include_next")))
      nh = HState::HeaderOK;
    u32 hi = 0;
    if (t.is(Kind::Ident, "__has_include") || t.is(Kind::Ident, "__has_embed") ||
        t.is(Kind::Ident, "__has_include_next"))
      hi = 1;
    else if (hasInclude == 1 && t.is(Kind::Punct, "("))
      hi = 2;
    hs = nh;
    hasInclude = hi;
    ws = false;
    nl = false;
    out.tokens.push(t);
  }
  void emitRange(Kind k, u32 first, u32 end) { emit(k, first, c.p + first, end - first); }

  // Body of a character or string literal after its opening quote; returns the index
  // after the closing quote, or 0 if the literal does not close on this line.
  u32 quoted(char q, u32 i) const {
    while (in(i)) {
      if (c[i] == '\n') return 0;
      if (c[i] == '\\') {
        if (!in(i + 1) || c[i + 1] == '\n') return 0;
        i += 2;
      } else if (c[i] == q) {
        return i + 1;
      } else {
        i++;
      }
    }
    return 0;
  }

  // Optional ud-suffix. [lex.ext]
  u32 udSuffix(u32 i) const {
    if (in(i) && isIdStart(c[i]))
      while (in(i) && isIdCont(c[i])) i++;
    return i;
  }

  // [lex.ppnumber], after the first character.
  u32 ppNumberRest(u32 i) const {
    while (in(i)) {
      char ch = c[i];
      bool more = in(i + 1);
      if ((ch == 'e' || ch == 'E' || ch == 'p' || ch == 'P') && more &&
          (c[i + 1] == '+' || c[i + 1] == '-'))
        i += 2;
      else if (isIdCont(ch) || ch == '.')
        i++;
      else if (ch == '\'' && more && isIdCont(c[i + 1]))
        i++;
      else
        break;
    }
    return i;
  }

  bool matchLit(const char* s, u32 i) const {
    for (; *s; s++, i++)
      if (at(i) != *s || !in(i)) return false;
    return true;
  }

  // [lex.pptoken]/5, second and third bullets, then the longest match.
  const char* punctAt(u32 i) const {
    if (matchLit("<::", i) && at(i + 3) != ':' && at(i + 3) != '>') return "<";
    if (matchLit("[::", i) && at(i + 3) != ':') return "[";
    if (matchLit("[:>", i)) return "[";
    for (const char* p : kPuncts)
      if (matchLit(p, i)) return p;
    return nullptr;
  }

  // Raw string after `R"`, read from p1 so that splices are reverted. `quote` is the
  // index of the opening quote in c. On success the token is emitted and the index of
  // the next character in c is returned; otherwise 0 with the error set.
  u32 rawString(u32 first, u32 quote) {
    u32 s = pos[quote] + 1;
    u32 d = s;
    for (;; d++) {
      if (d >= p1.n || d - s > 16) return fail("invalid raw string delimiter", first), 0;
      char ch = p1[d];
      if (ch == '(') break;
      if (ch == ')' || ch == '\\' || ch == '"' || ch == ' ' || ch == '\n' || ch == '\t')
        return fail("invalid raw string delimiter", first), 0;
    }
    u32 dlen = d - s;
    u32 e = d + 1;
    for (;; e++) {
      if (e + dlen + 2 > p1.n) return fail("unterminated raw string", first), 0;
      if (p1[e] == ')' && memcmp(p1.p + e + 1, p1.p + s, dlen) == 0 && p1[e + 1 + dlen] == '"')
        break;
    }
    u32 endPos = e + dlen + 2;  // position in p1 after the closing quote
    u32 next = quote;
    while (next < c.n && pos[next] < endPos) next++;
    u32 suffixEnd = udSuffix(next);
    // prefix R" from c, body from p1, ud-suffix from c
    u32 preLen = quote - first + 1, bodyLen = endPos - s, sufLen = suffixEnd - next;
    char* buf = arena.alloc(preLen + bodyLen + sufLen);
    memcpy(buf, c.p + first, preLen);
    memcpy(buf + preLen, p1.p + s, bodyLen);
    memcpy(buf + preLen + bodyLen, c.p + next, sufLen);
    emit(Kind::StrLit, first, buf, preLen + bodyLen + sufLen);
    return suffixEnd;
  }

  // Phase 3: decompose into preprocessing tokens. Comments and whitespace become flags.
  bool run() {
    u32 i = 0;
    while (i < c.n) {
      char ch = c[i];
      if (ch == '\n') {
        ws = false;
        nl = true;
        hs = HState::LineStart;
        hasInclude = 0;
        i++;
      } else if (isHSpace(ch)) {
        ws = true;
        i++;
      } else if (ch == '/' && at(i + 1) == '/') {
        // [lex.comment]
        while (in(i) && c[i] != '\n') i++;
        ws = true;
      } else if (ch == '/' && at(i + 1) == '*') {
        u32 j = i + 2;
        while (in(j + 1) && !(c[j] == '*' && c[j + 1] == '/')) j++;
        if (!in(j + 1)) return fail("unterminated comment", i);
        i = j + 2;
        ws = true;
      } else if ((hs == HState::HeaderOK || hasInclude == 2) && (ch == '<' || ch == '"')) {
        char close = ch == '<' ? '>' : '"';
        u32 j = i + 1;
        while (in(j) && c[j] != '\n' && c[j] != close) j++;
        if (!in(j) || c[j] == '\n') return fail("unterminated header name", i);
        emitRange(Kind::HeaderName, i, j + 1);
        i = j + 1;
      } else if (isIdStart(ch)) {
        u32 j = i;
        while (in(j) && isIdCont(c[j])) j++;
        Str id(c.p + i, j - i);
        if (at(j) == '"' && in(j) && oneOf(id, kRawPrefixes)) {
          u32 next = rawString(i, j);
          if (!out.ok) return false;
          i = next;
        } else if (at(j) == '"' && in(j) && oneOf(id, kStrPrefixes)) {
          u32 e = quoted('"', j + 1);
          if (!e) return fail("unterminated string literal", i);
          e = udSuffix(e);
          emitRange(Kind::StrLit, i, e);
          i = e;
        } else if (at(j) == '\'' && in(j) && oneOf(id, kStrPrefixes)) {
          u32 e = quoted('\'', j + 1);
          if (e) {
            e = udSuffix(e);
            emitRange(Kind::CharLit, i, e);
            i = e;
          } else {
            emitRange(Kind::Ident, i, j);
            i = j;
          }
        } else {
          emitRange(oneOf(id, kAlt) ? Kind::Punct : Kind::Ident, i, j);
          i = j;
        }
      } else if (isDigit(ch) || (ch == '.' && in(i + 1) && isDigit(c[i + 1]))) {
        u32 e = ppNumberRest(i + 1);
        emitRange(Kind::Number, i, e);
        i = e;
      } else if (ch == '"' || ch == '\'') {
        u32 e = quoted(ch, i + 1);
        if (e) {
          e = udSuffix(e);
          emitRange(ch == '"' ? Kind::StrLit : Kind::CharLit, i, e);
          i = e;
        } else if (dialect.loneQuote) {
          emitRange(Kind::Other, i, i + 1);
          i++;
        } else {
          return fail(ch == '"' ? "unmatched \"" : "unmatched '", i);  // [lex.pptoken]/1
        }
      } else if (const char* p = punctAt(i)) {
        u32 len = static_cast<u32>(strlen(p));
        emit(Kind::Punct, i, p, len);
        i += len;
      } else {
        emitRange(Kind::Other, i, i + 1);
        i++;
      }
    }
    return true;
  }
};

}  // namespace

LexResult lex(const Dialect& dialect, Str source, Arena& arena) {
  LexResult r;
  if (!wellFormedUtf8(source)) {
    r.ok = false;
    r.error = "the file is not well-formed UTF-8";
    return r;
  }
  Lexer lx(dialect, arena, r);
  lx.phase1(source);
  lx.phase2();
  lx.run();
  free(lx.p1.p);
  free(lx.c.p);
  free(lx.line.p);
  free(lx.pos.p);
  return r;
}

}  // namespace pp
