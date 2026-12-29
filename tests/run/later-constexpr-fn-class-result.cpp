// expect: not in the reference yet
// [expr.const.core]/2: a constexpr function returning an object of class type, created within the evaluation (slice 3;
// S52 stopped at the class object, S53 stops at the class result)
struct P { int a, b; };
constexpr P mk(int x) { return P{x, x + 1}; }
static_assert(mk(2).b == 3);
int main() { return 0; }
