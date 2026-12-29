// expect: exit 8
// [dcl.pre]/13, [expr.const.init]/7: a static_assert-declaration and a constexpr variable in a block, calling a constexpr
// function on a const local usable in constant expressions (S52)
constexpr int f(int x) { return x + 1; }
int g() { const int k = 3; static_assert(f(k) == 4); constexpr int m = f(k) * 2; return m; }
int main() { return g(); }
