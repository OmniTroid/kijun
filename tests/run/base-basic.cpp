// expect: exit 63
// [class.derived.general]/1, /2: a base class subobject; members of the base are members of the
// derived class ([class.member.lookup]/4), also through a chain of single inheritance
struct A { int a; int get() const { return a; } };
struct B : A { int b; int sum() const { return a + b + get(); } };
struct C : B { int c; void set(int x) { a = x; b = x + 1; c = x + 2; } };
int main() {
  int r = 0;
  C c;
  c.set(10);
  if (c.a == 10 && c.b == 11 && c.c == 12) r += 1;
  if (c.get() == 10 && c.sum() == 31) r += 2;
  C* p = &c;
  p->a = 5;
  if (p->get() == 5 && p->sum() == 21) r += 4;
  B b;
  b.a = 1; b.b = 2;
  if (b.sum() == 4) r += 8;
  const C& k = c;
  if (k.get() == 5 && k.c == 12) r += 16;
  c.A::a = 7;
  if (c.B::get() == 7 && c.C::a == 7 && p->A::get() == 7) r += 32;
  return r;
}
