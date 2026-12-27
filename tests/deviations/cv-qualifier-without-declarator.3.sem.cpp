// expect: ill-formed
// [dcl.type.cv]/1: `const` and an enum-specifier without an init-declarator
const enum E { e };
int main() { return e; }
