// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/4: two calls of `lit` evaluate its string-literal twice, and the values the two
// constexpr pointers keep are associated with those two evaluations (S54). GCC accepts it (catalogue entry
// string-literal-nonunique-comparison-constant).
constexpr const char* lit() { return "foo"; }
constexpr const char* p = lit();
constexpr const char* q = lit();
static_assert(p == q);
int main() { return 0; }
