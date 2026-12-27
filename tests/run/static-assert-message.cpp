// expect: exit 0
// [dcl.pre]/12, [lex.string.uneval]/2: unevaluated-strings, their universal-character-names and simple escape
// sequences replaced; a raw string literal and concatenated string literals are string-literals
static_assert(true, "café \"quoted\"\n");
static_assert(true, R"(raw)");
static_assert(true, "con" "catenated");
static_assert(true, "");
int main() { return 0; }
