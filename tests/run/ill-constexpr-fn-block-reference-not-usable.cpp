// expect: ill-formed
// [expr.const.core]/2.2: control passes through the declaration of a block variable of reference type with static storage
// duration that is not usable in constant expressions (dynamically initialized: h is not constexpr)
int h() { return 3; }
constexpr int f() { static const int& r = h(); return r; }
static_assert(f() == 3);
int main() { return 0; }
