// expect: ill-formed
// [expr.const.core]/2, [expr.const.init]/7: `*p` reads an object that is not usable in constant expressions
int g;
constexpr int* p = &g;
static_assert(*p == 0);
int main() { return 0; }
