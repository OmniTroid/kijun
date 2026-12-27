// expect: ill-formed
// [dcl.type.cv]/1: `const` and a class-specifier without an init-declarator, in a block
int main() { const struct S { int x; }; return 0; }
