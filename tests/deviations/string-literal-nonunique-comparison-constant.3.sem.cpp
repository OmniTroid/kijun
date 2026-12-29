// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/4: `p` and `q` are associated with two evaluations of the string-literal "foo",
// whose objects could be one with both at one offset: not a core constant expression (S54). GCC accepts it (catalogue
// entry string-literal-nonunique-comparison-constant).
constexpr const char* p = "foo";
constexpr const char* q = "foo";
static_assert(p == q);
int main() { return 0; }
