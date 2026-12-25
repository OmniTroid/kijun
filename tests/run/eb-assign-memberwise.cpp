// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.copy.assign]/12: an implicit copy assignment operator that is not trivial assigns each
// scalar member by the built-in operator, which reads it ([basic.indet]/2)
struct M { int v; M& operator=(const M& o) { v = o.v; return *this; } };
struct X { M m; int k; };
int main() { X x, y; x.m.v = 1; y = x; return y.m.v; }
