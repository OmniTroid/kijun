// expect: exit 9
// [basic.lookup.elab]/2: the qualified terminal name of an elaborated-type-specifier is looked up
// type-only, so `struct A::x` and `enum A::E` find the class and the enumeration their variables hide
// (before S31: not in the reference yet), declared before them or after
namespace A {
  struct x { int v; };
  int x = 1;
  int y = 2;
  struct y { int w; };
  int E = 3;
  enum E { a, b };
}
int main() {
  struct A::x t{1};
  struct A::y u{1};
  enum A::E e = A::b;
  return A::x + A::y + A::E + t.v + u.w + e;
}
