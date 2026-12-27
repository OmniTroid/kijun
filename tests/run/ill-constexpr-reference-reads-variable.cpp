// expect: ill-formed
// [expr.const.core]/2: reading through a constexpr reference an object that is not usable in constant expressions
int g;
constexpr int& rg = g;
static_assert(rg == 0);
int main() { return 0; }
