// expect: exit 2
// [expr.const.core]/2 (S63): the pointer to the new object held by a member of a local aggregate
struct S { int* p; };
constexpr int g() { S s{new int(2)}; int v = *s.p; delete s.p; return v; }
static_assert(g() == 2);
int main() { return g(); }
