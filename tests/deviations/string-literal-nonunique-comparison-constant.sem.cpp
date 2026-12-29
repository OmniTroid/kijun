// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/4: the two calls evaluate the string-literal twice, so the pointer values are
// associated with different evaluations and could point to the same offset within one string literal object: not a
// core constant expression (the draft's b2). GCC accepts it (catalogue entry string-literal-nonunique-comparison-constant).
constexpr const char* lit() { return "foo"; }
constexpr bool same() { return lit() == lit(); }
static_assert(same());
int main() { return 0; }
