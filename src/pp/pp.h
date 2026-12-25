#pragma once
#include "lex.h"

namespace pp {

struct Config {
  Dialect dialect;
  Vec<Str> dirs;           // search list for <...>, in order
  StrMap<Str> answers;     // feature-test answers (inputs)
  StrMap<bool> absent;     // built-in names not provided (input)
  u64 stepLimit = 4000000; // policy: macro replacement steps per run of text
  u32 maxDepth = 200;      // policy: include nesting
};

struct Result {
  bool ok = true;
  const char* error = nullptr;
  Vec<Token> tokens;
};

// Translation phases 1 to 4. `predef` (may be null) is processed first for its macro
// definitions; its text output is dropped.
Result preprocess(const Config& cfg, const char* predef, const char* path, Arena& arena);

}  // namespace pp
