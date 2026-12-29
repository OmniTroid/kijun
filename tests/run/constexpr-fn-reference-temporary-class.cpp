// expect: exit 6
// [class.temporary]/6, [dcl.init.aggr]: a constexpr reference bound to a class temporary initialized by aggregate
// initialization whose element is a call of a constexpr function: each scalar is folded to its value
struct S { int a, b; };
constexpr int f() { return 4; }
constexpr const S& r = S{f(), 2};
int main() { return r.a + r.b; }
