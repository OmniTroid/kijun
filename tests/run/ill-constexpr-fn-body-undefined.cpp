// expect: ill-formed
// [expr.const.core]/2: "an invocation of an undefined constexpr function", met in a body: `g` is defined after the point
// (MODEL.md 9.2 [I]) (S52)
constexpr int g();
constexpr int f() { return g(); }
static_assert(f() == 1);
constexpr int g() { return 1; }
int main() { return 0; }
