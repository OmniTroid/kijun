// expect: ill-formed
// [expr.eq]/4.1, [expr.const.core]/2: `a + 2` represents the address past the end of the complete object `a`, `b` that
// of another complete object: the result of `==` is unspecified, not a core constant expression. GCC accepts it
// (catalogue entry past-the-end-complete-object-comparison-constant).
int a[2], b[2];
constexpr bool eq(const int* p, const int* q) { return p == q; }
static_assert(!eq(a + 2, b));
int main() { return 0; }
