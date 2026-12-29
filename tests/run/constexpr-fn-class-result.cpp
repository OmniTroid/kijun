// expect: exit 3
// [expr.const.core]/2, [dcl.constexpr]/4: a constexpr function returning an object of class type, created within the
// evaluation as the temporary `mk(2)` materializes (S55; S52 stopped at the class object, S53 at the class result)
struct P { int a, b; };
constexpr P mk(int x) { return P{x, x + 1}; }
static_assert(mk(2).b == 3);
int main() { return mk(2).b; }
