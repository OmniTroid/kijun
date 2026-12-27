// expect: exit 9
// [dcl.spec.general]/1, [dcl.constexpr]/6: a class or an enumeration defined after constexpr (and static, and a
// redundant const, [dcl.type.cv]/1) in the decl-specifier-seq of a variable's definition
constexpr struct S { int a; } s{1};
constexpr enum E { e1, e2 } e = e2;
constexpr const struct T { int b; } t{2};
static constexpr struct U { int c; } u{1};
int main() {
  static constexpr struct { int a; } v{2};
  constexpr struct W { int w; } w{2};
  return s.a + e + t.b + u.c + v.a + w.w;
}
