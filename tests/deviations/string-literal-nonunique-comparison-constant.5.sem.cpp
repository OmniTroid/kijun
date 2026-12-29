// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/4: a pointer value from outside the evaluation, of one evaluation of "foo",
// compared with the evaluation of "foo" in the body (S54). GCC accepts it (catalogue entry
// string-literal-nonunique-comparison-constant).
constexpr bool isFoo(const char* a) { return a == "foo"; }
constexpr const char* p = "foo";
static_assert(isFoo(p));
int main() { return 0; }
