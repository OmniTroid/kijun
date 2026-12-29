// expect: exit 6
// [expr.const.init]/8, [class.temporary]/6: the class temporary a constexpr reference extends, of const-qualified type,
// initialized by aggregate initialization with a call of a constexpr function, is usable in constant expressions; GCC
// rejects reading its member (catalogue entry constexpr-reference-class-temporary; S54)
struct S { int a, b; };
constexpr int f() { return 4; }
constexpr const S& r = S{f(), 2};
static_assert(r.a == 4);
int main() { return r.a + r.b; }
