// expect: exit 8
// [expr.const.core]/2: a static member function, defined in its class, called after the class is complete (S52)
struct S { static constexpr int sf(int x) { return x * 2; } };
static_assert(S::sf(3) == 6);
enum E { e = S::sf(4) };
int main() { return e; }
