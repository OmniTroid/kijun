// expect: exit 0
// [conv.bool], [expr.unary.op]/9, [expr.log.and]/1, [expr.cond]/1: a constant pointer converted to bool: the null
// pointer value is false, any other true
int g;
constexpr int* p = &g;
constexpr int* n = nullptr;
constexpr bool b = p;
constexpr bool bn = n;
static_assert(b && !bn && !n && (p && !n) && (n || p) && (p ? 1 : 0));
int main() { return bn; }
