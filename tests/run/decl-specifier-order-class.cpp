// expect: exit 0
// [dcl.spec.general]/1: static, constexpr and inline after a type name or another keyword in a member-declaration
// ([class.static.data]/3, /4)
struct S { int a; };
struct C {
  int static m;
  S static constexpr cs{1};
  int const static constexpr k = 1;
  int inline static v = 2;
  int static inline w = 3;
  const static int c = 4;
  unsigned static int u;
  S static f() { return S{5}; }
  int static constexpr g = 6;
};
int C::m = 4;
unsigned int C::u = 0;
static_assert(C::cs.a == 1 && C::k == 1 && C::c == 4 && C::g == 6);
int main() { return C::m + C::v + C::w + C::f().a + C::u - 14; }
