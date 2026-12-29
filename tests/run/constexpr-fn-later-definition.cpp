// expect: exit 8
// [expr.const.core]/2 (MODEL.md 9.2 [I]: "undefined" read at the point): a constexpr function that calls one declared
// before it and defined after it is a constant expression where the callee's definition precedes the point (S52)
constexpr int g();
constexpr int f() { return g(); }
constexpr int g() { return 1; }
static_assert(f() == 1);
constexpr int h(int x);
constexpr int k(int x) { return h(x) + 1; }
constexpr int h(int x) { return x * 2; }
int main() { constexpr int v = k(3); static_assert(v == 7); return v + f(); }
