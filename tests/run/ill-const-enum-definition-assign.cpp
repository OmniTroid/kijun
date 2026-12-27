// expect: ill-formed
// [dcl.type.cv]/1: a variable declared with `const` and an enum-specifier is const
int main() { const enum E { a, b } e = b; e = a; return e; }
