// expect: not in the reference yet
// [expr.const.core]/2: a local aggregate whose destruction invokes a user-provided constexpr destructor (slice 3; S53
// stops)
struct D { int v; constexpr ~D() {} };
constexpr int f() { D d{3}; return d.v; }
static_assert(f() == 3);
int main() { return 0; }
