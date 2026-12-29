// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2, [class.copy.ctor]/15: the trivial copy of `u.s` reads its members, which are not
// within their lifetime: `v` is the active member of `u` (S57; before, the copy read zeros and was called constant)
struct S { int a; };
union U { int v; S s; };
constexpr U u = {.v = 1};
constexpr S x = u.s;
int main() { return x.a; }
