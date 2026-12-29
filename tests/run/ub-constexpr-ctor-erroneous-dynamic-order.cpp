// expect: undefined
// [expr.const.const]/4, [basic.start.static]/2, [class.cdtor]/1: the constexpr constructor leaves `b` uninitialized, so
// the result object has an erroneous constituent value and `S s(5);` is not constant-initialized but dynamically
// initialized after `y`, whose initializer reads `s.a` before s's constructor begins: undefined (Clang's and GCC's
// binaries read the zero-initialized 0)
struct S { int a, b; constexpr S(int x) : a(x) {} };
int f();
int y = f();
S s(5);
int f() { return s.a; }
int main() { return y; }
