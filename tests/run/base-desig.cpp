// expect: exit 15
// [dcl.init.aggr]/4, /6: in a designated initialization of a class with a base, the base class
// subobject without a clause is initialized from its default member initializers or from {}
struct A { int a1 = 7, a2; };
struct B : A { int b; int c; };
struct N { int n; N() : n(42) {} };
struct DN : N { int y; };
int main() {
  int r = 0;
  B b{.b = 1};
  if (b.a1 == 7 && b.a2 == 0 && b.b == 1 && b.c == 0) r += 1;
  B b2 = {.c = 2};
  if (b2.a1 == 7 && b2.b == 0 && b2.c == 2) r += 2;
  DN d{.y = 5};
  if (d.n == 42 && d.y == 5) r += 4;
  B b3 = {};
  if (b3.a1 == 7 && b3.c == 0) r += 8;
  return r;
}
