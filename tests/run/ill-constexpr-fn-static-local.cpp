// expect: ill-formed
// [expr.const.core]/2: a control flow that passes through a declaration of a block variable with static storage duration
// that is not usable in constant expressions (S52)
constexpr int f() { static int k = 1; return k; }
static_assert(f() == 1);
int main() { return 0; }
