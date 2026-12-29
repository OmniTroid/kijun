// expect: ill-formed
// [expr.const.core]/2: the lvalue-to-rvalue conversion of an automatic variable that is not usable in constant
// expressions (not constexpr, not of const integral type), whose lifetime did not begin within the evaluation, through
// a pointer passed to a constexpr function
constexpr int get(const int* p) { return *p; }
int main() { int x = 3; static_assert(get(&x) == 3); return 0; }
