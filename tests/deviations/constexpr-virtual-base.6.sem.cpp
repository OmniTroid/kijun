// expect: exit 7
// [class.base.init]/7, /15, [basic.start.static]/2, [expr.const.core]/2: constexpr constructors of classes with virtual base
// classes in constant evaluations, the virtual base class subobject initialized by the most derived object's constructor
// (D's V(7), L's V(1) for a complete L), and a namespace-scope D constant-initialized, read by an earlier dynamic
// initialization (S56)
int f();
int y = f();
struct V { int v; constexpr V(int x) : v(x) {} };
struct L : virtual V { constexpr L() : V(1) {} };
struct R : virtual V { constexpr R() : V(2) {} };
struct D : L, R { int d; constexpr D() : V(7), d(3) {} };
D dd;
constexpr int h() { D x; L l; return x.v * 10 + x.d + l.v * 100; }
static_assert(h() == 173);
int f() { return dd.v; }
int main() { return y; }
