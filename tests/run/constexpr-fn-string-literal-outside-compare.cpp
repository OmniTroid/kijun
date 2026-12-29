// expect: exit 3
// [expr.const.core]/2, [basic.compound]/4: two constexpr pointers into string literal objects compared within an
// evaluation: `q`'s value is `p`'s, so both are associated with one evaluation of the string-literal and point into one
// object (constant evaluation records the evaluation, MODEL.md 9.2 [D]; S53 stopped), and so is `id(p)`'s; `p + 1` points
// into it at another offset
constexpr const char* lit() { return "foo"; }
constexpr const char* id(const char* s) { return s; }
constexpr bool eq(const char* a, const char* b) { return a == b; }
constexpr const char* p = lit();
constexpr const char* q = p;
constexpr const char* r = id(p);
static_assert(eq(p, q));
static_assert(eq(p, r) && p == r);
static_assert(!eq(p, p + 1) && eq(p + 1, q + 1));
int main() { return eq(p, q) + eq(q, r) + (p[1] == 'o'); }
