// expect: exit 8
// [class.static.data]/4, [expr.const.core]/2: const and constexpr static data members initialized in their class by calls
// of constexpr functions, usable in constant expressions (S52)
constexpr int f(int v) { return v + 1; }
struct S { static const int x = f(1); static constexpr int y = f(x) + 1; };
enum E { e = S::x + S::y };
int main() { return e + S::x; }
