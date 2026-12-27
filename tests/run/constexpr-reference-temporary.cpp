// expect: exit 11
// [expr.const.init]/8: a temporary of const-qualified literal type whose lifetime is extended to that of a variable
// usable in constant expressions is potentially usable in constant expressions
constexpr const int& rt = 5;
const int& rt2 = 6;
static_assert(rt == 5 && rt2 == 6);
constexpr int k = rt2;
int main() { return rt + k; }
