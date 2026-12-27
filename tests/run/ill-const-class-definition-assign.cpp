// expect: ill-formed
// [dcl.type.cv]/1: a variable declared with `const` and a class-specifier is const
const struct S { int a; } s{1};
int main() { s.a = 2; return 0; }
