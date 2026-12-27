// expect: ill-formed
// [lex.string.uneval]/2: an unevaluated-string that contains a numeric-escape-sequence is ill-formed; a
// static_assert-message that is a string-literal is one ([dcl.pre]/12). GCC accepts it (catalogue entry
// unevaluated-string-numeric-escape).
static_assert(true, "\x41");
int main() { return 0; }
