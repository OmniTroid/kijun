// expect: ill-formed
// [expr.const.core]/2: an invocation of a non-constexpr function, beside constexpr ones
constexpr int f() { return 1; }
int g() { return 1; }
static_assert(g() + f() == 2);
int main() { return 0; }
