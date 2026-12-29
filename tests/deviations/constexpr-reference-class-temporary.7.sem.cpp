// expect: exit 2
// [expr.const.init]/8, [class.temporary]/6: the class temporary a constexpr reference extends, initialized by a call of a
// constexpr function returning an object of class type, folded as its values (S55), is usable in constant expressions;
// GCC rejects reading its member (catalogue entry constexpr-reference-class-temporary)
struct P { int a, b; };
constexpr P mk(int x) { return P{x, x + 1}; }
constexpr const P& r = mk(1);
static_assert(r.b == 2);
int main() { return r.b; }
