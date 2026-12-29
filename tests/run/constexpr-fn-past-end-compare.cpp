// expect: exit 1
// [expr.eq]/4: a pointer past the end of one array compared with a pointer into another that does not represent the
// address of a complete object compares unequal; only against the address of a complete object is the result
// unspecified (S53: before, the machine called every past-the-end pointer against another object unspecified)
int a[2], b[2];
constexpr bool eq(const int* p, const int* q) { return p == q; }
static_assert(!eq(a + 2, b + 1));
int main() { return !eq(a + 2, b + 1) && a + 2 != b + 1; }
