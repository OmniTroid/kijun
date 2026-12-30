// expect: ill-formed
// [expr.const.core]/2, [basic.life]/9 (S69): the placement argument points to `p`, which an int does not transparently replace,
// though at run time the new int becomes `p.a`, its corresponding direct subobject ([intro.object]/2)
#include <new>
struct P { int a; int b; };
constexpr int f() { P p{1, 2}; new (&p) int(5); return p.a; }
static_assert(f() == 5);
int main() { return 0; }
