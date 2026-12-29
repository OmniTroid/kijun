// expect: exit 3
// [class.dtor]/13, [expr.const.core]/2: a local aggregate whose destruction at the end of its block invokes a
// user-provided constexpr destructor (S55; S53 stopped at the destruction, slice 3)
struct D { int v; constexpr ~D() {} };
constexpr int f() { D d{3}; return d.v; }
static_assert(f() == 3);
int main() { return f(); }
