// expect: exit 0
// [class.temporary]/6, [expr.const.init]/8: a constexpr aggregate whose reference member binds a class temporary of
// type `const L`, extended to the aggregate's lifetime, so potentially usable in constant expressions (S44)
struct L { int v; };
struct T { const L& m; };
constexpr T t{L{1}};
static_assert(t.m.v == 1);
int main() { return 0; }
