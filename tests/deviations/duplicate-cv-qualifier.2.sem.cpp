// expect: ill-formed
// [dcl.type.general]/2: `const` before and after a class-specifier
const struct S { int a; } const s{1};
int main() { return s.a - 1; }
