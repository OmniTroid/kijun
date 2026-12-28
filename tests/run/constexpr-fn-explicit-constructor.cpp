// expect: exit 0
// [class.ctor.general]/1: `constexpr` and an explicit-specifier among the decl-specifiers of a constructor, in either order
// (before S51 `explicit constexpr S(int)` was called ill-formed, "'explicit' outside the declaration of a constructor")
struct S {
  int v;
  explicit constexpr S(int a) : v(a) {}
  constexpr explicit S(long) : v(2) {}
};
int main() { S s(1); S t(2L); return s.v + t.v - 3; }
