// expect: ill-formed
// [expr.const.core]/2: "an invocation of a non-constexpr function": the destruction of a local at the end of its block
// invokes a user-provided destructor not declared constexpr ([class.dtor]/9)
struct D { int v; constexpr D(int x) : v(x) {} ~D() {} };
constexpr int f() { D d(1); return d.v; }
static_assert(f() == 1);
int main() { return 0; }
