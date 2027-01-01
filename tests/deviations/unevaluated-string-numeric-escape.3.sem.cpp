// expect: ill-formed
// [lex.string.uneval]/2: the unevaluated-string of a deleted-function-body ([dcl.fct.def.general]/1) with a numeric-escape-sequence (S86); GCC accepts it
struct S { S() = delete("\x41"); };
int main() {}
