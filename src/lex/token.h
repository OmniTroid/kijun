#pragma once
#include "../pp/token.h"
#include "literal.h"

// Mirrors formal/Cxx/Lex/Token.lean: translation phases 5 and 6.
namespace lex {

enum class TokKind : u8 { Keyword, Ident, Punct, Int, Float, Char, String, Bool, Nullptr, Udl, BadNumber };

struct Token {
  TokKind kind;
  u32 line;
  // The origin of the preprocessing token it was converted from (pp::Origin); of the first, for
  // string-literals concatenated in phase 6.
  pp::Origin origin = pp::Origin::Main;
  Str text;        // keyword, identifier, punctuator spelling; malformed number
  IntLit intLit;
  FloatLit floatLit;
  CharLit charLit;
  StrLit strLit;
  bool boolean;
  const char* udlKind;  // "int", "float", "char", "string"
  Str udlSpelling, udlSuffix;
};

struct Tokens {
  bool ok = true;
  char error[300];
  Vec<Token> tokens;
};

// Phases 5 and 6. [lex.pptoken]/3: every token must have the form of a keyword, an
// identifier, a literal, or an operator or punctuator.
void convert(const Target& t, const Dialect& d, const Vec<pp::Token>& in, Arena& arena, Tokens& out);

// One line describing a token, as formal/Cxx/Lex/Token.lean's `describe`.
void describe(const Target& t, const Token& tok, FILE* f);

extern const char* const kKeywords[];
extern const u32 kKeywordCount;

}  // namespace lex
