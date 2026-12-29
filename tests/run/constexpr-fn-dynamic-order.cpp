// expect: exit 13
// [basic.start.static]/2, [expr.const.core]/2: a call of a constexpr function whose body reads a variable not usable in
// constant expressions is not a constant expression, so `x` is dynamically initialized: `g`, called by the earlier
// dynamic initialization of `y`, reads 0 (Clang and GCC: 13) (S52)
int g();
int y = g();
int n = 3;
constexpr int f() { return n; }
int x = f();
int g() { return x + 10; }
int main() { return y + x; }
