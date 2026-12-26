#pragma once
#include "lex.h"

namespace pp {

struct Config {
  Dialect dialect;
  Vec<Str> dirs;           // search list for <...>, in order
  // The position in `dirs` from which on its directories are the implementation's headers (component
  // 12); NONE in the preprocessor modes, whose search list is -I's only (Directive.lean, `implFrom`).
  u32 implFrom = ~0u;
  // Whether an angled #include of a header of the standard library the search does not find stops as
  // not in the reference yet (the phase-7 modes) rather than as a header not found ([cpp.include]/6).
  bool libraryStop = false;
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

// The configuration of phases 1 to 4 for a mode (Directive.lean, `Config.forMode`): in the phase-7
// modes the implementation's headers, `lib`, come at the end of the angled search list.
void forMode(Config& cfg, bool phase7, Str lib);

// Translation phases 1 to 4. `predef` (may be null) is processed first for its macro
// definitions; its text output is dropped. The main file's tokens have origin `origin`.
Result preprocess(const Config& cfg, const char* predef, const char* path, Arena& arena,
                  Origin origin = Origin::Main);

}  // namespace pp
