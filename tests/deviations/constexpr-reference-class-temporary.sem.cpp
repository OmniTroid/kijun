// expect: exit 0
// [expr.const.init]/8, /9: a temporary of const-qualified literal type whose lifetime is extended to that of a
// constexpr reference is potentially usable in constant expressions, so its members are read in one. GCC rejects
// it (catalogue entry constexpr-reference-class-temporary).
struct P { int x; int y; };
constexpr const P& rp = P{1, 2};
static_assert(rp.y == 2);
int main() { return 0; }
