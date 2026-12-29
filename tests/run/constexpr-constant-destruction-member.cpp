// expect: exit 7
// [dcl.constexpr]/6, [expr.const.defns]/3: constant destruction of a constexpr aggregate with a member whose destructor
// is a user-provided constexpr destructor ([class.dtor]/13: the member destroyed by the aggregate's defaulted destructor)
struct M { int v; constexpr ~M() { v = 0; } };
struct A { M m; int k; };
constexpr A x{{3}, 4};
static_assert(x.m.v + x.k == 7);
int main() { return x.m.v + x.k; }
