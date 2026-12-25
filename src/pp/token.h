#pragma once
#include "../support/base.h"

namespace pp {

// [lex.pptoken]
enum class Kind : u8 { Ident, Number, CharLit, StrLit, HeaderName, Punct, Other, Placemarker };

struct Token {
  Kind kind;
  bool ws;   // preceded by whitespace
  bool nl;   // first token on its logical source line
  u32 line;  // physical line of its first character
  Str text;
  u32 hide = 0;  // hide set id: macro names no longer available for replacement, [cpp.rescan]/3
  bool directive = false;  // part of a pragma or other directive line kept in the output

  bool is(Kind k, Str s) const { return kind == k && text == s; }
  bool isPunct(Str s) const { return is(Kind::Punct, s); }
  bool isIdent(Str s) const { return is(Kind::Ident, s); }
  bool isHash() const { return isPunct("#") || isPunct("%:"); }
  bool isHashHash() const { return isPunct("##") || isPunct("%:%:"); }
};

}  // namespace pp
