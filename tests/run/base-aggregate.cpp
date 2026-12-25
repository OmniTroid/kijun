// expect: exit 127
// [dcl.init.aggr]/1, /2: a class with a public base is an aggregate whose first element is the
// base class subobject; braces may be elided for it (/15); an element without a clause is
// initialized from its default member initializer or from {} (/6)
struct A { int a1, a2; };
struct B : A { int b; };
struct C : B { int c = 9; };
struct E {};
struct DE : E { int x; };
struct N { int n; N() : n(42) {} };
struct DN : N { int y; };
int main() {
  int r = 0;
  B b1 = {{1, 2}, 3};
  if (b1.a1 == 1 && b1.a2 == 2 && b1.b == 3) r += 1;
  B b2 = {1, 2, 3};                // braces elided for the base
  if (b2.a1 == 1 && b2.a2 == 2 && b2.b == 3) r += 2;
  B b3 = {{4}};
  if (b3.a1 == 4 && b3.a2 == 0 && b3.b == 0) r += 4;
  C c1 = {{{5, 6}, 7}};
  if (c1.a1 == 5 && c1.a2 == 6 && c1.b == 7 && c1.c == 9) r += 8;
  C c2 = {1, 2, 3, 4};
  if (c2.a1 == 1 && c2.b == 3 && c2.c == 4) r += 16;
  DE de = {{}, 5};                 // the empty base has no elements; its clause appertains to it
  if (de.x == 5) r += 32;
  DN dn = {{}, 3};                 // a base that is not an aggregate, from {}
  DN dm = {};
  if (dn.n == 42 && dn.y == 3 && dm.n == 42 && dm.y == 0) r += 64;
  return r;
}
