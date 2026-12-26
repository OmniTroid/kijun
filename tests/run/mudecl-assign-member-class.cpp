// expect: exit 0
// [class.copy.assign]/7, /9, /12: X's implicit copy assignment operator assigns its member of type D by D's
// implicit copy assignment operator, the one overload resolution selects among D's and those D's
// using-declarator names; D's is trivial still, so a union with a member of type D can be assigned
struct B { int v; };
struct D : B { using B::operator=; int w; };
struct X { D m; int k = 0; };
union U { D d; int i; };
int main() {
  X a, b; b.m.v = 1; b.m.w = 2; b.k = 3;
  a = b;
  if (a.m.v != 1 || a.m.w != 2 || a.k != 3) return 1;
  U u1, u2;
  u2.d = D{{4}, 5};
  u1 = u2;
  if (u1.d.v != 4 || u1.d.w != 5) return 2;
  B x{6};
  u1.d = x;
  if (u1.d.v != 6 || u1.d.w != 5) return 3;
  return 0;
}
