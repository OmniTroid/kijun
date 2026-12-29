// expect: ill-formed
// [expr.const.core]/2: an lvalue-to-rvalue conversion of a non-active member of a union: `e`, a member without scalars,
// is active, not the first member `v` (S57; before, the read was taken for one of `v`'s zero)
struct E {};
union U { int v; E e; };
constexpr U u = {.e = {}};
static_assert(u.v == 0);
int main() { return 0; }
