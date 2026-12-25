// expect: ill-formed
// [class.copy.assign]/7: the implicit move assignment operator is deleted, as `M& operator=(M&)` cannot take an xvalue, and ignored; the copy assignment operator `X& operator=(X&)` cannot take the rvalue
struct M { int v; M& operator=(M&) { return *this; } }; struct X { M m; }; int main() { X x{{2}}; x = X{{1}}; return x.m.v; }
