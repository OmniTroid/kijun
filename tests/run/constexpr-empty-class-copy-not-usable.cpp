// expect: exit 0
// [expr.const.core]/2, [class.copy.ctor]/15 (S65; a bug before): the trivial copy of an object of an empty class reads no
// scalar, so it applies no lvalue-to-rvalue conversion, and copying an object not usable in constant expressions is a constant
// expression: before S65 both tools called `constexpr E c = e;` ill-formed
struct E { };
const E e{};
constexpr E c = e;
struct F { explicit F() = default; };
inline const F f{};
constexpr F d = f;
constexpr int g() { F x = f; return 1; }
static_assert(g() == 1);
int main() { return 0; }
