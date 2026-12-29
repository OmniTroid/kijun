// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/4: the two members of the aggregate are initialized by two evaluations of "foo"
// (S54). GCC accepts it (catalogue entry string-literal-nonunique-comparison-constant).
struct P { const char* a; const char* b; };
constexpr P x{"foo", "foo"};
static_assert(x.a == x.b);
int main() { return 0; }
