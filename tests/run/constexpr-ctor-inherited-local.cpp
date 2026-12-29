// expect: exit 4
// [namespace.udecl]/13, [class.inhctor.init]/1: a local initialized by an inherited constexpr constructor, the invocation
// of the base class's constructor checked ([expr.const.core]/2)
struct B { int v; constexpr B(int x) : v(x) {} };
struct D : B { using B::B; int w = 1; };
constexpr int f() { D d(3); return d.v + d.w; }
static_assert(f() == 4);
int main() { return f(); }
