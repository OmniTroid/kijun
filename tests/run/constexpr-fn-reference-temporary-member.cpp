// expect: exit 9
// [class.temporary]/6 (its second note), [dcl.init.aggr], [expr.const.init]/1: a constexpr aggregate whose reference
// member binds the temporary a call of a constexpr function materializes; the temporary persists for the aggregate's
// lifetime and is one of its constituent values, folded to its value
constexpr int f() { return 4; }
struct T { const int& m; int n; };
constexpr T t{f(), f() + 1};
static_assert(t.m == 4 && t.n == 5);
int main() { return t.m + t.n; }
