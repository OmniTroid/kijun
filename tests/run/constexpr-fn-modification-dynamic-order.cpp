// expect: exit 5
// [basic.start.static]/2, [expr.const.core]/2: a body that modifies an object whose lifetime did not begin within the
// evaluation is not a constant expression: `x` is dynamically initialized after `y` reads it (S52)
int g();
int y = g();
int n = 1;
constexpr int w() { n = 5; return 2; }
int x = w();
int g() { return x; }
int main() { return y * 10 + n; }
