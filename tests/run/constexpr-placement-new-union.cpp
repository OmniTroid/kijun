// expect: exit 3
// [expr.const.core]/2: a placement new-expression whose placement argument points to an object transparently replaceable
// by the new one ([basic.life]/9: corresponding direct subobjects of a union created within the evaluation) in storage whose
// duration began within the evaluation is a core constant expression: [class.union.general]/6's way to switch the active
// member, in a constexpr function
#include <new>
struct M { int v; constexpr M() : v(1) {} constexpr ~M() {} };
struct N { int v; constexpr N(int x) : v(x) {} constexpr ~N() {} };
union U { M m; N n; constexpr U() : m() {} constexpr ~U() {} };
constexpr int f() { U u; u.m.~M(); new (&u.n) N(3); int r = u.n.v; u.n.~N(); return r; }
static_assert(f() == 3);
enum E { e = f() };
int main() { return e; }
