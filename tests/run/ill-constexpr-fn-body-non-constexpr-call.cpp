// expect: ill-formed
// [expr.const.core]/2: "an invocation of a non-constexpr function", met by the evaluation of a constexpr function's body
// in the machine's constant mode (S52)
int h() { return 1; }
constexpr int f(bool b) { return b ? h() : 2; }
static_assert(f(false) == 2);
static_assert(f(true) == 1);
int main() { return 0; }
