// expect: exit 0
// [over.best.ics.general]/7, [over.ics.ref]/1: an argument of class D has a derived-to-base
// conversion to each of its base classes, ambiguous ones included ([over.best.ics.general]/2:
// the conversion may still be ill-formed); [over.ics.rank]/4.4: to B, derived from A, it is better
// than to A, so f(B&) is selected even though A is an ambiguous base of D
struct A { };
struct B : A { };
struct C : A { };
struct D : B, C { };
struct X { };
struct E : B, X { };
int f(A&) { return 1; }
int f(B&) { return 2; }
int g(A*) { return 3; }
int g(B*) { return 4; }
int h(X&) { return 5; }
int h(A&) { return 6; }
int h(B&) { return 7; }
int main() {
  D d;
  E e;
  if (f(d) != 2 || f(e) != 2) return 1;
  if (g(&d) != 4 || g(&e) != 4) return 2;
  return h(static_cast<B&>(e)) - 7;
}
