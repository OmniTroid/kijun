// expect: ill-formed
// [expr.const.core]/2, [basic.indet]/2 (S63): reading the indeterminate value of a default-initialized int with dynamic
// storage duration ([basic.indet]/1)
constexpr int f() { int* p = new int; int v = *p; delete p; return v; }
static_assert(f() == 1);
int main() { return 0; }
