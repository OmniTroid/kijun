// expect: exit 0
// [class.copy.assign]/7, /12: M declares only M::operator=(M&), so it has no move assignment operator (/4);
// for the xvalue member of class M, overload resolution selects B's move assignment operator, named by M's
// using-declarator, so X's implicit move assignment operator is not deleted, and it assigns the member as
// if by that call: the B subobject of the member only (/9 calls it trivial, B's being trivial)
struct B { int v = 0; };
struct M : B { using B::operator=; int w = 0; M& operator=(M& o) { v = o.v; w = o.w; return *this; } };
struct X { M m; };
X make() { X x; x.m.v = 1; x.m.w = 2; return x; }
int main() {
  X a;
  a = make();
  if (a.m.v != 1) return 1;
  return a.m.w == 0 ? 0 : 2;
}
