// expect: exit 0
// [class.virtual]/2: the final overriders for the B subobject and the C subobject of D differ (the
// draft's example: A::f for B's A, C::f for C's A); a secondary polymorphic base has its own
// virtual table pointer, so converting to it changes the address
struct A { int x = 0; virtual int f() { return 1; } };
struct B : A { };
struct C : A { int f() override { return 2; } };
struct D : B, C { };
struct P { int p; virtual int k() { return 5; } };
struct Q { int q; virtual int k() { return 6; } };
struct R : P, Q { int k() override { return 7 + p + q; } };
int main() {
  D d;
  B* pb = &d;
  C* pc = &d;
  A* pab = pb;
  A* pac = pc;
  if (pab->f() != 1 || pac->f() != 2 || pc->f() != 2 || pb->f() != 1) return 1;
  R r;
  r.p = 10;
  r.q = 20;
  Q* pq = &r;
  if ((void*)pq == (void*)&r) return 2;
  if (pq->k() != 37 || static_cast<P*>(&r)->k() != 37) return 3;
  return 0;
}
