// expect: exit 0
// [dcl.init.aggr]/2: the elements of an aggregate are its direct base classes in declaration
// order, then its members; /15: brace elision through the bases; an expression of a base's type
// appertains to that base
struct A { int a1, a2; };
struct B { int b; };
struct E { };
struct C : A, B, E { int c; };
int main() {
  C x = {{1, 2}, {3}, {}, 4};
  C y = {5, 6, 7, {}, 8};
  B bb{9};
  C z = {A{10, 11}, bb, E{}, 12};
  if (x.a1 + x.a2 + x.b + x.c != 10) return 1;
  if (y.a1 != 5 || y.a2 != 6 || y.b != 7 || y.c != 8) return 2;
  if (z.a1 != 10 || z.a2 != 11 || z.b != 9 || z.c != 12) return 3;
  C w = {1};
  return w.a2 + w.b + w.c;
}
