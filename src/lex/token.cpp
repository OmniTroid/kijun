// Mirrors formal/Cxx/Lex/Token.lean.
#include "token.h"

namespace lex {

// [lex.key], without the alternative tokens, which are not identifiers.
const char* const kKeywords[] = {
    "alignas",      "alignof",     "asm",           "auto",          "bool",
    "break",        "case",        "catch",         "char",          "char16_t",
    "char32_t",     "char8_t",     "class",         "co_await",      "co_return",
    "co_yield",     "concept",     "const",         "const_cast",    "consteval",
    "constexpr",    "constinit",   "continue",      "contract_assert", "decltype",
    "default",      "delete",      "do",            "double",        "dynamic_cast",
    "else",         "enum",        "explicit",      "export",        "extern",
    "false",        "float",       "for",           "friend",        "goto",
    "if",           "inline",      "int",           "long",          "mutable",
    "namespace",    "new",         "noexcept",      "nullptr",       "operator",
    "private",      "protected",   "public",        "register",      "reinterpret_cast",
    "requires",     "return",      "short",         "signed",        "sizeof",
    "static",       "static_assert", "static_cast", "struct",        "switch",
    "template",     "this",        "thread_local",  "throw",         "true",
    "try",          "typedef",     "typeid",        "typename",      "union",
    "unsigned",     "using",       "virtual",       "void",          "volatile",
    "wchar_t",      "while"};
const u32 kKeywordCount = sizeof(kKeywords) / sizeof(kKeywords[0]);

namespace {

// [lex.digraph]/2: an alternative token behaves as its primary spelling.
Str primary(Str s) {
  static const char* const alt[][2] = {
      {"<%", "{"},    {"%>", "}"},     {"<:", "["},     {":>", "]"},   {"%:", "#"},     {"%:%:", "##"},
      {"and", "&&"},  {"bitor", "|"},  {"or", "||"},    {"xor", "^"},  {"compl", "~"},  {"bitand", "&"},
      {"and_eq", "&="}, {"or_eq", "|="}, {"xor_eq", "^="}, {"not", "!"}, {"not_eq", "!="}};
  for (auto& a : alt)
    if (s == Str(a[0])) return Str(a[1]);
  return s;
}

FloatFormat floatFormat(const Target& t, FloatKind k) {
  switch (k) {
    case FloatKind::Float: return kBinary32;
    case FloatKind::Double: return kBinary64;
    case FloatKind::LongDouble: return t.longDouble;
  }
  return kBinary64;
}

// A pp-number as a literal. A token that matches both a user-defined-literal and another
// literal kind is the latter ([lex.ext]/1).
const char* numberToken(const Target& t, const Dialect& d, Str text, Token& tok) {
  const char* err = nullptr;
  Parse p = integerLiteral(t, d, text, tok.intLit, err);
  if (p == Parse::Ok) { tok.kind = TokKind::Int; return nullptr; }
  if (p == Parse::Error) return err;
  Chars cs = decodeUtf8(text);
  auto cut = [&](u32 rest) {
    // the spelling without the suffix; suffix characters may be multi-byte
    u32 bytes = 0;
    for (u32 i = 0; i < rest; i++) bytes += cs[i] < 0x80 ? 1 : cs[i] < 0x800 ? 2 : cs[i] < 0x10000 ? 3 : 4;
    tok.udlSpelling = Str(text.p, bytes);
    tok.udlSuffix = Str(text.p + bytes, text.n - bytes);
  };
  BigNat num, den;
  u32 rest;
  if (floatValue(cs, num, den, rest)) {
    FloatKind k;
    if (floatSuffix(cs, rest, k)) {
      // [lex.fcon]/4: out of range is ill-formed; the extension gives infinity
      u64 bits;
      if (!roundFloat(floatFormat(t, k), num, den, bits) && !d.floatOverflowInfinity)
        err = "floating-point literal is out of range";
      tok.kind = TokKind::Float;
      tok.floatLit = FloatLit{k, num, den};
    } else if (isUdSuffix(cs, rest)) {
      tok.kind = TokKind::Udl;
      tok.udlKind = "float";
      cut(rest);
    } else {
      err = "not a valid literal";
    }
  } else {
    BigNat v;
    bool decimal;
    if (intDigits(d, cs, v, decimal, rest) && isUdSuffix(cs, rest)) {
      tok.kind = TokKind::Udl;
      tok.udlKind = "int";
      cut(rest);
    } else {
      err = "not a valid literal";
    }
    v.release();
  }
  free(cs.p);
  return err;
}

}  // namespace

void convert(const Target& t, const Dialect& d, const Vec<pp::Token>& in, Arena& arena, Tokens& out) {
  bool prevAvail = false;
  u32 avail = 0;  // parenthesis depth inside the arguments of an `availability` attribute
  auto fail = [&](u32 line, const char* msg, Str what) {
    out.ok = false;
    snprintf(out.error, sizeof out.error, "line %u: %s '%.*s'", line, msg, what.n, what.p);
  };
  for (u32 i = 0; i < in.n && out.ok;) {
    const pp::Token& p = in[i];
    if (p.directive) {  // pragmas were acted on in phase 4
      i++;
      continue;
    }
    Token tok{};
    tok.line = p.line;
    tok.origin = p.origin;
    tok.text = p.text;
    u32 next = i + 1;
    u32 availNext = avail;
    if (p.isPunct("(")) availNext = avail > 0 ? avail + 1 : prevAvail ? 1 : 0;
    else if (p.isPunct(")")) availNext = avail > 0 ? avail - 1 : 0;
    switch (p.kind) {
      case pp::Kind::Ident: {
        bool kw = false;
        for (u32 k = 0; k < kKeywordCount && !kw; k++) kw = p.text == Str(kKeywords[k]);
        if (p.text == Str("true") || p.text == Str("false")) {
          tok.kind = TokKind::Bool;
          tok.boolean = p.text == Str("true");
        } else if (p.text == Str("nullptr")) tok.kind = TokKind::Nullptr;
        else tok.kind = kw ? TokKind::Keyword : TokKind::Ident;
        break;
      }
      case pp::Kind::Punct: {
        Str s = primary(p.text);
        if (s == Str("#") || s == Str("##")) fail(p.line, "stray", p.text);
        tok.kind = TokKind::Punct;
        tok.text = s;
        break;
      }
      case pp::Kind::Number: {
        if (const char* err = numberToken(t, d, p.text, tok)) {
          if (d.lazyNumber || (d.availabilityVersion && avail > 0)) tok.kind = TokKind::BadNumber;
          else fail(p.line, err, p.text);
        }
        break;
      }
      case pp::Kind::CharLit: {
        Str suffix;
        if (const char* err = charLiteral(t, d, p.text, tok.charLit, suffix)) {
          fail(p.line, err, p.text);
        } else if (suffix.n == 0) {
          tok.kind = TokKind::Char;
        } else {
          tok.kind = TokKind::Udl;
          tok.udlKind = "char";
          tok.udlSpelling = Str(p.text.p, p.text.n - suffix.n);
          tok.udlSuffix = suffix;
        }
        break;
      }
      case pp::Kind::StrLit: {
        // phase 5: adjacent string-literals are concatenated
        Vec<Str> texts;
        u32 j = i;
        while (j < in.n && in[j].kind == pp::Kind::StrLit && !in[j].directive) texts.push(in[j++].text);
        next = j;
        Str suffix;
        if (const char* err = stringLiteral(t, d, texts.p, texts.n, tok.strLit, suffix, arena)) {
          fail(p.line, err, p.text);
        } else if (suffix.n == 0) {
          tok.kind = TokKind::String;
        } else {
          tok.kind = TokKind::Udl;
          tok.udlKind = "string";
          tok.udlSuffix = suffix;
          u32 len = 0;
          for (u32 k = 0; k < texts.n; k++) len += texts[k].n + (k ? 1 : 0);
          char* buf = arena.alloc(len ? len : 1);
          u32 o = 0;
          for (u32 k = 0; k < texts.n; k++) {
            if (k) buf[o++] = ' ';
            memcpy(buf + o, texts[k].p, texts[k].n);
            o += texts[k].n;
          }
          tok.udlSpelling = Str(buf, len);
        }
        free(texts.p);
        break;
      }
      default:
        fail(p.line, "stray", p.text);
        break;
    }
    if (out.ok) out.tokens.push(tok);
    prevAvail = p.isIdent("availability");
    avail = availNext;
    i = next;
  }
}

void describe(const Target& t, const Token& tok, FILE* f) {
  auto str = [&](Str s) { fwrite(s.p, 1, s.n, f); };
  switch (tok.kind) {
    case TokKind::Keyword: fputs("keyword ", f); str(tok.text); break;
    case TokKind::Ident: fputs("identifier ", f); str(tok.text); break;
    case TokKind::Punct: fputs("punct ", f); str(tok.text); break;
    case TokKind::Bool: fputs(tok.boolean ? "bool true" : "bool false", f); break;
    case TokKind::Nullptr: fputs("nullptr", f); break;
    case TokKind::Int: {
      // decimal digits of a value of any size
      BigNat v = tok.intLit.value.copy();
      char buf[64];
      u32 n = 0;
      if (v.isZero()) buf[n++] = '0';
      while (!v.isZero() && n < sizeof buf) buf[n++] = static_cast<char>('0' + v.divSmall(10));
      fprintf(f, "int %s ", spelling(tok.intLit.type));
      while (n > 0) fputc(buf[--n], f);
      v.release();
      break;
    }
    case TokKind::Float: {
      FloatKind k = tok.floatLit.kind;
      FloatFormat fmt = k == FloatKind::Float ? kBinary32 : k == FloatKind::Double ? kBinary64 : t.longDouble;
      const char* name = k == FloatKind::Float ? "float" : k == FloatKind::Double ? "double" : "long double";
      u64 bits;
      if (!roundFloat(fmt, tok.floatLit.num, tok.floatLit.den, bits))
        bits = static_cast<u64>(2 * fmt.emax + 1) << (fmt.precision - 1);  // infinity
      if (fmt == kBinary32) fprintf(f, "float %s %08llx", name, static_cast<unsigned long long>(bits));
      else fprintf(f, "float %s %016llx", name, static_cast<unsigned long long>(bits));
      break;
    }
    case TokKind::Char:
      fprintf(f, "char %s %lld", tok.charLit.multi ? "int" : typeName(tok.charLit.kind), tok.charLit.value);
      break;
    case TokKind::String:
      fprintf(f, "string %s %u ", typeName(tok.strLit.kind), tok.strLit.units.n);
      for (u32 i = 0; i < tok.strLit.units.n; i++)
        fprintf(f, i ? " %llu" : "%llu", static_cast<unsigned long long>(tok.strLit.units[i]));
      break;
    case TokKind::Udl:
      fprintf(f, "udl %s ", tok.udlKind);
      str(tok.udlSuffix);
      fputc(' ', f);
      str(tok.udlSpelling);
      break;
    case TokKind::BadNumber: fputs("badnumber ", f); str(tok.text); break;
  }
  fputc('\n', f);
}

}  // namespace lex
