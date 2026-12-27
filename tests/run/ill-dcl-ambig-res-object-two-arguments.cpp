// expect: ill-formed
// [dcl.ambig.res]/1: `int(a) * 2` is no parameter-declaration, so `S x(int(a), int(a) * 2);` declares an object, and no
// constructor of S takes two arguments ([over.match.ctor])
struct S { int v; S(int x) : v(x) {} };
int main() { int a = 2; S x(int(a), int(a) * 2); return 0; }
