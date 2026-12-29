// expect: ill-formed
// [expr.const.core]/2, [class.copy.ctor]/16: a copy of a union keeps its active member, `e`, which has no scalars, so
// reading `w.v` reads a non-active member
struct E {};
union U { int v; E e; };
constexpr U u = {.e = {}};
constexpr U w = u;
static_assert(w.v == 0);
int main() { return 0; }
