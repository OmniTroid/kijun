// expect: exit 4
// [expr.const.core]/2, [expr.call]/4 (S61): a pseudo-destructor call for the active member of a union in a constant expression,
// then another member made active by assignment
using I = int;
union U { int i; long l; };
constexpr int f() { U u; u.i = 1; u.i.~I(); u.l = 4; return u.l; }
static_assert(f() == 4);
int main() { return f(); }
