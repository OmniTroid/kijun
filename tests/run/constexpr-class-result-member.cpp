// expect: exit 15
// [dcl.init.aggr]/4, [dcl.constexpr]/4: a member of a constexpr aggregate initialized by a constexpr constructor and
// another by a call returning a class object: each member's values by the constant evaluation of its initialization
struct S { int v; constexpr S(int x) : v(x * 2) {} };
struct Q { int a, b; };
constexpr Q mkq(int x) { return Q{x, x + 1}; }
struct T { S s; Q q; int k; };
constexpr T t{S(3), mkq(4), 0};
static_assert(t.s.v == 6 && t.q.a == 4 && t.q.b == 5);
int main() { return t.s.v + t.q.a + t.q.b; }
