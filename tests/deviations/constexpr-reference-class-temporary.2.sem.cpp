// expect: exit 0
// [expr.const.init]/6, /7, /8: a reference is potentially-constant; one bound to a temporary of class type by a
// constant expression is usable in constant expressions, and so is the temporary
struct P { int x; int y; };
const P& rp = P{1, 2};
static_assert(rp.y == 2);
int main() { return 0; }
