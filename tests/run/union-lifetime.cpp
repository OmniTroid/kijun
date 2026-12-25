// expect: exit 15
// [class.union.general]/5 (its example): an assignment through member accesses creates the union
// members it nominates; [class.union.general]/3, [basic.compound]/4: members share the address
union A { int x; int y[4]; };
struct B { A a; };
union C { B b; int k; };
int f() {
  C c;                           // does not start the lifetime of any union member
  c.b.a.y[3] = 4;                // creates c.b and c.b.a.y
  return c.b.a.y[3];
}
union U { int i; int j; long l; };
int main() {
  int r = 0;
  if (f() == 4) r += 1;
  U u = {1};
  if (&u.i == &u.j && (void*)&u.l == (void*)&u) r += 2;
  if (static_cast<U*>(static_cast<void*>(&u.l)) == &u) r += 4;
  u.j = 2;
  u.j += 3;                      // j is active
  if (u.j == 5 && sizeof(U) == sizeof(long)) r += 8;
  return r;
}
