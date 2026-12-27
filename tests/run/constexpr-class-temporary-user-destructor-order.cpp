// expect: exit 0
// [basic.start.static]/2, [expr.const.core]/2, [class.temporary]/4: the temporary's destruction, the last step of the
// full-expression, invokes a user-provided destructor, a non-constexpr function, so `x` is initialized dynamically
// after `y`
struct T { int v; ~T() {} };
int f();
int y = f();
int x = T{5}.v;
int f() { return x; }
int main() { return y; }
