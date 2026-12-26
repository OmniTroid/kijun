// expect: exit 0
// [namespace.udecl]/10 (example: "using A::x; OK, hides struct B::x"), [basic.scope.scope]/4: a class and a
// variable do not correspond, so the using-declarations naming them do not conflict, whichever comes
// first; the class is hidden ([basic.lookup.general]/4) but found by an elaborated-type-specifier
namespace A { int x = 7; int y = 8; }
namespace B { struct x { int n; }; struct y { int m; }; }
using B::x;
using A::x;
using A::y;
using B::y;
int main() {
  struct x x1;
  x1.n = 1;
  struct y y1;
  y1.m = 2;
  return x + y + x1.n + y1.m == 18 ? 0 : 1;
}
