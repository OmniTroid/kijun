// expect: ill-formed
// [dcl.type.cv]/1: `const` and a class-specifier in a member-declaration without a member-declarator
struct X { const struct S { int a; }; };
int main() { return 0; }
