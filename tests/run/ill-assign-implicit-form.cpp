// expect: ill-formed
// [class.copy.assign]/2: a member whose copy assignment operator takes `M&` makes the implicit one `X& operator=(X&)`, which cannot assign a const X
struct M { int v; M& operator=(M&) { return *this; } }; struct X { M m; }; int main() { const X cx{{1}}; X x{{2}}; x = cx; return x.m.v; }
