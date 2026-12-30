// expect: ill-formed
// [expr.const.core]/2, [class.dtor]/18 (S61; MODEL.md 9.1 [I], docs/UNCLEAR.md): an automatic object of a class with a trivial
// destructor destroyed explicitly and then at the end of its block, the trivial destructor invoked for an object whose
// lifetime has ended
struct S { int v = 1; };
constexpr int f() { S s; s.~S(); return 0; }
static_assert(f() == 0);
int main() { return 0; }
