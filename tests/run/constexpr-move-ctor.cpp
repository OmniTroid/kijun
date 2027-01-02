// expect: exit 0
// [dcl.constexpr], [expr.const.core]/2 (S91): constexpr move constructors, user-provided and implicitly defined
// ([class.copy.ctor]/13), and move assignment operators in constant evaluation; a returned local is move-eligible
// ([expr.prim.id.unqual]/15) and moved (no copy elision in a constant expression)
struct M { int v; constexpr M(int x) : v(x) {} constexpr M(const M& o) : v(o.v + 100) {} constexpr M(M&& o) : v(o.v + 10) {}
  constexpr M& operator=(M&& o) { v = o.v + 20; return *this; } constexpr M& operator=(const M& o) { v = o.v + 200; return *this; } };
struct S { M m; };
constexpr int f() { S a{M(1)}; S b = static_cast<S&&>(a); return b.m.v; }
static_assert(f() == 11);
constexpr int g() { S a{M(1)}; S b{M(2)}; b = static_cast<S&&>(a); return b.m.v; }
static_assert(g() == 21);
constexpr M h() { M a(1); return a; }
static_assert(h().v == 11);
constexpr int k() { M a(1); return M(static_cast<M&&>(a)).v; }
static_assert(k() == 11);
int main() { return f() + g() - 32; }
