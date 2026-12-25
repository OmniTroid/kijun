// expect: exit 255
// [class.member.lookup]/3, /4: a declaration in the derived class hides the base's of that name;
// qualified names `B::m` and `D::B::m` reach the hidden ones ([class.derived.general]/1, note)
struct A {
  int x = 1;
  int f() const { return 10; }
  int g() const { return f(); }       // A::f, whatever the derived class declares
  static int s;
  enum { K = 3 };
  typedef int T;
  struct In { int v = 5; };
};
int A::s = 4;
struct B : A {
  int x = 2;                          // hides A::x
  int f() const { return 20; }        // hides A::f
  int both() const { return x + A::x + f() + A::f(); }
};
struct C : B {
  char x = 3;                         // hides B::x
  int h() const { return x + B::x + A::x + B::A::x; }
  T t = K;                            // A::T and A::K, found through B
  In in;
};
int main() {
  int r = 0;
  C c;
  if (c.x == 3 && c.B::x == 2 && c.A::x == 1 && c.C::B::A::x == 1) r += 1;
  if (c.f() == 20 && c.A::f() == 10 && c.g() == 10 && c.B::g() == 10) r += 2;
  if (c.both() == 33 && c.h() == 7) r += 4;
  if (c.s == 4 && C::s == 4 && B::A::s == 4 && c.K == 3 && C::K == 3 && B::K == 3) r += 8;
  C::T v = 6;
  C::In in;
  B::A::In in2;
  if (v == 6 && in.v == 5 && in2.v == 5 && c.in.v == 5 && c.t == 3) r += 16;
  C* p = &c;
  p->B::x = 12;
  p->A::x = 11;
  if (p->x == 3 && c.B::x == 12 && p->A::x == 11 && p->both() == 53) r += 32;
  B b;
  if (b.both() == 33 && b.A::g() == 10) r += 64;
  if (sizeof(c.B::x) == sizeof(int) && sizeof(C::x) == 1) r += 128;
  return r;
}
