// expect: ill-formed
// [expr.const.core]/2, [basic.life]/8 (S61): a read of a member of an object whose lifetime an explicit destructor call ended
struct S { int v = 1; };
constexpr int f() { S s; s.~S(); return s.v; }
static_assert(f() == 1);
int main() { return 0; }
