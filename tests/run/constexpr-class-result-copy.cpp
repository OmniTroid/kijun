// expect: exit 11
// [dcl.constexpr]/4, [class.copy.elision]/1: copy elision is not performed in a constant expression, so `return s;`
// copies the local by the copy constructor (move-eligible, [expr.prim.id.unqual]/15; no move constructor), in the
// constant evaluation of the constexpr variable's initializer
struct S { int v; constexpr S(int x) : v(x) {} constexpr S(const S& o) : v(o.v + 10) {} };
constexpr S mk() { S s(1); return s; }
constexpr S t = mk();
static_assert(t.v == 11);
int main() { return t.v; }
