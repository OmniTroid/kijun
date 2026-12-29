// expect: exit 6
// [intro.execution]/16: in a constant evaluation the open orders are lexical (MODEL.md 14); the results here do not
// depend on the order, so --order rtl gives the same, and `x`'s constant initializer is evaluated at the point (S52)
constexpr int sq(int a) { return a * a; }
constexpr int sub(int a, int b) { return a - b; }
constexpr int h() { int i = 1; int a = sq(i) + sq(i + 1); return sub(a, sq(2)); }
static_assert(h() == 1);
int x = sub(sq(3), sq(2)) + h();
int main() { return x; }
