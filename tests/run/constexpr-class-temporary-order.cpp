// expect: exit 5
// [basic.start.static]/2, [expr.const.core]/2: `x`'s initializer is a constant expression (a class temporary created
// within it), so it is constant initialization, before the dynamic initialization of `y` (S48; before S48 dynamic,
// and f returned 0)
struct S { int v; };
int f();
int y = f();
int x = S{5}.v;
int f() { return x; }
int main() { return y; }
