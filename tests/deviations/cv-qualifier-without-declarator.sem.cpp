// expect: ill-formed
// [dcl.type.cv]/1: `const` and a class-specifier without an init-declarator
const struct S { int a; };
int main() { return 0; }
