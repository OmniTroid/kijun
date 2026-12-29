// expect: exit 9
// [dcl.constexpr]/4, [expr.const.init]/1: a constexpr variable initialized by a call returning an object of class type
// whose constructor and member functions are constexpr; its members' values the constant evaluation gives, usable in
// constant expressions (S55)
struct P { int a, b; constexpr P(int x) : a(x), b(x * 2) {} };
constexpr P mk(int x) { P p(x); p.b += 1; return p; }
constexpr P p = mk(3);
static_assert(p.a == 3 && p.b == 7);
int main() { return p.a + p.b - 1; }
