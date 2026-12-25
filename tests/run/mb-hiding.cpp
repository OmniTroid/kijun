// expect: exit 0
// [class.member.lookup]/3: a declaration in the class hides the members of all its base classes of
// that name; /5: a base class subobject whose lookup set is empty does not take part in the merge
struct A { int x; int f() { return 1; } };
struct B { int x; int f() { return 2; } };
struct C : A, B { int x; int f() { return 3; } };
struct E { int y; };
struct F : A, E { };
int main() {
  C c;
  c.x = 7;
  c.A::x = 1;
  c.B::x = 2;
  F g;
  g.y = 4;
  g.x = 5;
  return c.x + c.f() + c.A::f() + c.B::f() + g.y + g.x - 7 - 6 - 9;
}
