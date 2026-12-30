// expect: ill-formed
// [intro.object]/2, [basic.life]/2, /9, [expr.const.core]/2 (S62; docs/UNCLEAR.md): in S's constructor body the lifetime of
// the object under construction has not begun (its initialization is not complete), so an M created in the storage of its
// member m is a complete object, not m's corresponding direct subobject: m is not transparently replaceable by it, and the
// placement new-expression is not a core constant expression
#include <new>
struct M { int v; };
struct S { M m; constexpr S() : m{1} { new (&m) M{2}; } };
constexpr int f() { S s; return s.m.v; }
static_assert(f() == 2);
int main() { return 0; }
