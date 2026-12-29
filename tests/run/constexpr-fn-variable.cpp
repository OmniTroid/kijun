// expect: exit 7
// [dcl.constexpr]/6, [expr.const.core]/2: a constexpr variable initialized by a call of a constexpr function is
// constant-initialized, and usable in constant expressions after it ([expr.const.init]/7) (S52)
constexpr int f(int a) { return a + 1; }
constexpr int x = f(2);
static_assert(x == 3);
enum E { e = x + 1 };
int main() { constexpr int y = f(x); static_assert(y == 4); return e + y - 1; }
