// expect: exit 4
// [expr.const.core]/2, [dcl.constexpr]/4 (S63): a class with a constexpr constructor and destructor created and deleted
// within a constant evaluation
struct S { int v; constexpr S(int x) : v(x) {} constexpr ~S() { v = 0; } };
constexpr int f() { S* p = new S(4); int v = p->v; delete p; return v; }
static_assert(f() == 4);
int main() { return f(); }
