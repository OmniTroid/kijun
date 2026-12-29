// expect: ill-formed
// [expr.const.core]/2: an lvalue-to-rvalue conversion through a pointer parameter of an object that is not usable in
// constant expressions and whose lifetime did not begin within the evaluation
int g = 3;
constexpr int rd(const int* p) { return *p; }
static_assert(rd(&g) == 3);
int main() { return 0; }
