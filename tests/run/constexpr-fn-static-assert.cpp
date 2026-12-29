// expect: exit 0
// [dcl.pre]/13, [expr.const.core]/2, [dcl.constexpr]/4: the condition of a static_assert-declaration calls a constexpr
// function, evaluated in the machine's constant mode at the point (S52; S51 stopped)
constexpr int f() { return 3; }
static_assert(f() == 3);
static_assert(f() + f() == 6, "two calls");
static_assert(!(f() == 4));
int main() { return 0; }
