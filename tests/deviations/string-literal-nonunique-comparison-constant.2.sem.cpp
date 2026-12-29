// expect: ill-formed
// [expr.const.core]/2: the draft's b1, `+"foo" == "foo"` in a constexpr function's body: two evaluations of
// string-literals whose objects could be one. GCC accepts it (catalogue entry string-literal-nonunique-comparison-constant).
constexpr bool b1() { return +"foo" == "foo"; }
static_assert(b1());
int main() { return 0; }
