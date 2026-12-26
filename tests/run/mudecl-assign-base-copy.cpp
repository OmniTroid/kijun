// expect: exit 0
// [namespace.udecl]/4 (note), [class.copy.assign]/8 (note), [over.match.oper]/3, [namespace.udecl]/12: B's
// implicitly declared copy and move assignment operators, named by the using-declarator, are candidates of
// d = b as members of D; B::operator=(const B&) considered as a member of D does not correspond to D's
// implicit D::operator=(const D&) (/11), so it is not hidden; it assigns the B subobject only, and its result
// is the B subobject ([expr.call]/15)
struct B { int v = 0; };
struct D : B { using B::operator=; int w = 7; };
B make(int v) { B b; b.v = v; return b; }
int main() {
  D d;
  B b; b.v = 1;
  d = b;
  if (d.v != 1 || d.w != 7) return 1;
  const B cb = make(2);
  d = cb;
  if (d.v != 2 || d.w != 7) return 2;
  d = make(3);
  if (d.v != 3 || d.w != 7) return 3;
  B* p = &(d = b);
  if (p != static_cast<B*>(&d) || p->v != 1) return 4;
  D e; e.w = 9; e.v = 5;
  d = e;
  if (d.v != 5 || d.w != 9) return 5;
  return 0;
}
