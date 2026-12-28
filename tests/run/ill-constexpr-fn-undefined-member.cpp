// expect: ill-formed
// [expr.const.core]/2: a constexpr static member function declared in its class and defined after the point
struct S { static constexpr int f(); };
static_assert(S::f() == 1);
constexpr int S::f() { return 1; }
int main() { return 0; }
