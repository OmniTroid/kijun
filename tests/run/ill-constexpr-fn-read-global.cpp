// expect: ill-formed
// [expr.const.core]/2: an lvalue-to-rvalue conversion of an object that is not usable in constant expressions and whose
// lifetime did not begin within the evaluation (S52)
int n = 1;
constexpr int f() { return n; }
static_assert(f() == 1);
int main() { return 0; }
