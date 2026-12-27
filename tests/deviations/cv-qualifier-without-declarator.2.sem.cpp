// expect: ill-formed
// [dcl.type.cv]/1: `const` after a class-specifier without an init-declarator
struct S { int a; } const;
int main() { return 0; }
