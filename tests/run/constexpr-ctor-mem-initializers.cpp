// expect: exit 7
// [class.base.init]/13: the members are initialized in declaration order, a mem-initializer reading an earlier member
// ([expr.const.core]/2: `this` in a constexpr function being evaluated, through implicit member access), and the body's
// assignments to members of the object under construction are modifications of an object whose lifetime began within
// the evaluation
struct S {
  int a, b, c;
  constexpr S(int x) : a(x), b(a + 1), c(0) { c = a + b; }
};
constexpr int f() { S s(3); return s.c; }
static_assert(f() == 7);
int main() { return f(); }
