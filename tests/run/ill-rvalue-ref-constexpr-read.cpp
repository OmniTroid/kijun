// expect: ill-formed
// [expr.const.core]/2, [expr.const.init]/8 (S90): the temporary a constexpr rvalue reference to non-const binds is not usable in constant expressions
constexpr int&& r = 3; static_assert(r == 3); int main() { return 0; }
