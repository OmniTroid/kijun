// expect: exit 1
// [basic.start.static]/2, [expr.const.const]/2 (S92): `int (*p)(int) = g;` is constant initialization, so `p` holds its value
// before the dynamic initialization of `a` reads it
int g(int x) { return x + 1; }
int f();
int a = f();
int (*p)(int) = g;
int f() { return p ? 1 : 2; }
int main() { return a; }
