// expect: exit 47
// [expr.const.core]/2, [expr.const.init]/7: a body reads objects whose lifetime did not begin within the evaluation that
// are usable in constant expressions: a constexpr variable, a const integer variable with a constant initializer, an
// element of a constexpr array (S52)
constexpr int c = 3;
const int d = 4;
constexpr int a[4] = {1, 2, 3, 4};
constexpr int f() { return c + d; }
constexpr int at(int i) { return a[i] * 10; }
static_assert(f() == 7 && at(2) == 30);
enum E { e = at(3) };
int main() { return f() + e; }
