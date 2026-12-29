// expect: exit 4
// [basic.start.static]/2, [class.temporary]/6: `const int& r = f();` at namespace scope, `f` a constexpr function: the
// reference and the temporary it extends are constant-initialized, so a dynamic initialization before it reads 4 (before
// S54 the initialization was dynamic, and `g` read the reference before its initialization, [dcl.ref]/6)
constexpr int f() { return 4; }
int g();
int y = g();
const int& r = f();
int g() { return r; }
int main() { return y; }
