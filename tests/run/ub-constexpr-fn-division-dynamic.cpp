// expect: undefined
// [expr.const.core]/2, [basic.start.static]/2, [expr.mul]/4: a call of a constexpr function that divides by zero is not a
// constant expression, so `y` is dynamically initialized, at run time, where the division is undefined (S52)
constexpr int d(int x) { return 10 / x; }
int y = d(0);
int main() { return y; }
