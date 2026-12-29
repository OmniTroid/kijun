// expect: not in the reference yet
// [expr.const.core]/2, [basic.compound]/4: two constexpr pointers into string literal objects compared within an
// evaluation: whether their values are associated with one evaluation of a string-literal is not recorded by constant
// evaluation (MODEL.md 9.2 [I]; S53 stops); here `q`'s value is `p`'s, so they compare equal
constexpr const char* lit() { return "foo"; }
constexpr bool eq(const char* a, const char* b) { return a == b; }
constexpr const char* p = lit();
constexpr const char* q = p;
static_assert(eq(p, q));
int main() { return 0; }
