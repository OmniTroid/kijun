// expect: ill-formed: line 3: the unevaluated-string of a deleted-function-body has an encoding-prefix ([lex.string.uneval]/1)
// [lex.string.uneval]/1: no encoding-prefix in the unevaluated-string of a deleted-function-body (S86)
struct S { void f() = delete(u8"no"); };
int main() {}
