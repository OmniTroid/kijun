// expect: ill-formed
// [dcl.fct.def.default]/2: defaulted with `const X&` where the implicit one would take `X&`, it is defined as deleted
struct M { int v; M& operator=(M&) { return *this; } }; struct X { M m; X& operator=(const X&) = default; }; int main() { X x{{2}}, y{{1}}; x = y; return x.m.v; }
