// expect: ill-formed
// [dcl.type.cv]/1, [class.union.anon]/1: `const` on an anonymous union member
struct X { const union { int a; }; };
int main() { X x{}; return x.a; }
