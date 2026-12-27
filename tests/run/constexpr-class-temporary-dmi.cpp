// expect: exit 4
// [expr.const.core]/2, [dcl.init.aggr]/5, [class.mem.general]: a default member initializer of a class temporary's
// member in a constant expression (aggregate initialization; GCC rejects S().v, catalogue
// constexpr-value-initialization-dmi)
struct S { int v = 4; int w; };
static_assert(S{}.v == 4 && S{}.w == 0);
static_assert(S{1}.v == 1);
constexpr int k = S{}.v;
int main() { return k; }
