// expect: terminate
// [except.handle]/3: a pointer-to-member conversion ([conv.mem]) is not among the conversions by which an
// exception object of pointer-to-member type matches a handler, so `int B::*` does not match `int D::*`.
struct B { int m; }; struct D : B { int n; };
int main() { try { throw &B::m; } catch (int D::* p) { return p == &D::m; } return 0; }
