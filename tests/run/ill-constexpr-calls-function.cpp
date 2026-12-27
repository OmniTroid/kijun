// expect: ill-formed
// [expr.const.core]/2: an invocation of a non-constexpr function
int f() { return 1; }
constexpr int x = f();
int main() { return x; }
