// expect: exit 255
// [dcl.init.general]/16.6.2.1: an object of a base class initialized from an object of a derived
// class is copied from its base class subobject by the base's copy constructor ([over.best.ics.general]/7:
// a derived-to-base Conversion); [class.copy.assign]: so is the assignment, which selects the move
// assignment operator for an rvalue ([over.ics.rank]/3.2.3)
extern "C" int putchar(int);
struct A { int a = 1; };
struct B : A { int b = 2; };
struct P { int v; P(int x) : v(x) {} P(const P& o) : v(o.v + 100) {} };
struct Q : P { Q() : P(1) {} };
struct H { A x; int y; };
int take(A a) { return a.a; }
A give(const B& b) { return b; }
int main() {
  int r = 0;
  B b;
  b.a = 5;
  A a1 = b;
  A a2(b);
  A a3{b};                       // [dcl.init.list]/3.2: an element of a derived class
  if (a1.a == 5 && a2.a == 5 && a3.a == 5) r += 1;
  if (take(b) == 5 && give(b).a == 5) r += 2;
  A x;
  x = b;                         // the copy assignment, with its reference bound to the base
  if (x.a == 5) r += 4;
  x = B();                       // the move assignment
  if (x.a == 1) r += 8;
  Q q;
  P p = q;                       // the user-provided copy constructor of P
  if (p.v == 101) r += 16;
  H h = {b, 3};                  // [dcl.init.aggr]/15: the expression converts to the element's type
  if (h.x.a == 5 && h.y == 3) r += 32;
  const B cb = b;
  A a4 = cb;
  if (a4.a == 5) r += 64;
  A a5 = static_cast<A>(b);
  if (a5.a == 5) r += 128;
  return r;
}
