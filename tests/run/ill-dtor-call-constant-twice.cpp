// expect: ill-formed
// [expr.const.core]/2, [class.dtor]/18 (S61): a destructor invoked for an object whose lifetime has ended
struct S { int v = 1; };
constexpr int f() { S s; s.~S(); s.~S(); return 0; }
static_assert(f() == 0);
int main() { return 0; }
