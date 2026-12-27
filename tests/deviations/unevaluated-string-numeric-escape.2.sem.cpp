// expect: ill-formed
// [lex.string.uneval]/2: an octal-escape-sequence is a numeric-escape-sequence ([lex.ccon]/1)
static_assert(true, "\101");
int main() { return 0; }
