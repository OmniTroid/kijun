// expect: not in the reference yet
// [expr.const.core]/2: a constexpr function with a parameter of reference type, bound to a temporary created within the
// evaluation (slice 2; S52 stops)
constexpr int f(const int& r) { return r + 1; }
static_assert(f(3) == 4);
int main() { return 0; }
