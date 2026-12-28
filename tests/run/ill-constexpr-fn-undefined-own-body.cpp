// expect: ill-formed
// [expr.const.core]/2: a constexpr function is undefined within its own body, its definition not ended (MODEL.md 9.2 [I])
constexpr int f() { static_assert(f() == 1); return 1; }
int main() { return 0; }
