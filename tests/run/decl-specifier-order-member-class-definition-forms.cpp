// expect: exit 0
// [dcl.spec.general]/1: a class or an enumeration defined after static, constexpr and inline in any order, with
// const, in a member-declaration; and so after the specifier
struct O { static constexpr struct S { int a; } s{1}; };
struct O2 { inline static constexpr struct S { int a; } s{2}; };
struct O3 { static inline constexpr struct S { int a; } s{3}; };
struct O4 { constexpr static struct S { int a; } s{4}; };
struct O5 { static constexpr struct { int a; } s{5}; };
struct O6 { static const struct S { int a; } s; };
const O6::S O6::s{6};
struct O7 { const static constexpr struct S { int a; } s{7}; };
struct O8 { struct S { int a; } static constexpr s{8}; };
struct O9 { static constexpr enum E { x, y } e = y; };
struct O10 { enum { p, q } static constexpr e = q; };
static_assert(O::s.a == 1 && O2::s.a == 2 && O3::s.a == 3 && O4::s.a == 4 && O5::s.a == 5 && O7::s.a == 7 && O8::s.a == 8);
static_assert(O9::e == O9::y && O10::e == O10::q);
int main() { return O6::s.a - 6; }
