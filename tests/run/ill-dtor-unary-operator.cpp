// expect: ill-formed
// [expr.unary.op]/10 (S61): `~X()` in a member function is the unary operator applied to a value-initialized `X`, which has no
// operator~, not an explicit destructor call ([class.dtor]/16's note)
struct X { int f() { return ~X(); } };
int main() { return 0; }
