// expect: exit 2
// [basic.life]/9, /10, [expr.delete]/2, [expr.const.core]/2 (S63): in a constant evaluation, a placement new-expression creates an
// object in storage a new-expression of the evaluation allocated, after an explicit destructor call, and the delete-expression
// of its pointer deallocates that storage (docs/UNCLEAR.md)
#include <new>
struct S { int v; constexpr S(int x) : v(x) {} constexpr ~S() {} };
constexpr int f() { S* p = new S(1); p->~S(); S* q = new (p) S(2); int v = q->v; delete q; return v; }
static_assert(f() == 2);
int main() { return f(); }
