// expect: exit 9
// [expr.const.core]/2: constexpr functions and variables of a namespace, named through a using-declaration and a
// qualified name, in a constant evaluation (S52)
namespace N { constexpr int f(int x) { return x - 1; } constexpr int k = 10; }
namespace M { using N::f; constexpr int g() { return f(N::k); } }
static_assert(M::g() == 9);
int main() { return M::g(); }
