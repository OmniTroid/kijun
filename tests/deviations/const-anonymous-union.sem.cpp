// expect: ill-formed
// [dcl.type.cv]/1, [class.union.anon]/1: `const` on an anonymous union in a block
int main() { const union { int a; }; return 0; }
