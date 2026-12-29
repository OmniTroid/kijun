// expect: exit 9
// [expr.const.core]/2, [class.temporary]/6: a reference member of a local aggregate bound to a local and to a temporary
// the aggregate initialization extends (S53)
struct R { const int& r; int k; };
constexpr int f() { int x = 4; R a = {x, 1}; return a.r + a.k; }
constexpr int g() { R a = {3, 1}; return a.r + a.k; }
static_assert(f() == 5 && g() == 4);
int main() { return f() + g(); }
