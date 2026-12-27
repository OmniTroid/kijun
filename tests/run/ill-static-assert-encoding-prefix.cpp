// expect: ill-formed
// [dcl.pre]/12, [lex.string.uneval]/1: a string-literal with an encoding-prefix is not an unevaluated-string, so
// the static_assert-message is an expression `M`, and `M.size()` is ill-formed for an array
static_assert(true, u8"text");
int main() { return 0; }
