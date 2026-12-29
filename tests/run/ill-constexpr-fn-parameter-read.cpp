// expect: ill-formed
// [expr.const.core]/2, [expr.const.init]/7: a static_assert-declaration in a function body passes a parameter, not usable
// in constant expressions, to a constexpr function (S52)
constexpr int f(int x) { return x + 1; }
int g(int p) { static_assert(f(p) == 4); return p; }
int main() { return g(3); }
