// expect: exit 0
// [class.copy.assign]/7, /9, /12: M declares only M::operator=(M&), so it has no move assignment operator
// (/4); for the xvalue M subobject of Y, overload resolution selects B's move assignment operator, named by
// M's using-declarator, which is not a direct member of M: Y's implicit move assignment operator is not
// deleted and not trivial, and it assigns the B subobject of its M subobject only
struct B { int v = 0; };
struct M : B { using B::operator=; int w = 0; M& operator=(M& o) { v = o.v; w = o.w; return *this; } };
struct Y : M { };
Y make() { Y y; y.v = 3; y.w = 4; return y; }
int main() {
  Y b;
  b = make();
  if (b.v != 3) return 1;
  return b.w == 0 ? 0 : 2;
}
