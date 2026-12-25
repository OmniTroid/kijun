#pragma once
#include "../dialect.h"
#include "token.h"

namespace pp {

struct LexResult {
  bool ok = true;
  const char* error = nullptr;
  u32 errorLine = 0;
  Vec<Token> tokens;
};

// Translation phases 1 to 3 of one source file. [lex.phases]/1
LexResult lex(const Dialect& dialect, Str source, Arena& arena);

}  // namespace pp
