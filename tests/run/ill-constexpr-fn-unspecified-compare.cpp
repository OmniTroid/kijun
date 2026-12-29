// expect: ill-formed
// [expr.const.core]/2, [expr.rel]/4, /5: a relational comparison of pointers to two different complete objects, whose
// result is unspecified
constexpr bool lt(const int* p, const int* q) { return p < q; }
int a, b;
static_assert(lt(&a, &b) || !lt(&a, &b));
int main() { return 0; }
