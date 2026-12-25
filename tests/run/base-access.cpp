// expect: exit 255
// [class.access.base]/1, /2, /5, [class.protected]/1: the access of inherited members through
// public, protected and private base classes, and the default for `class` and `struct`
class B {
public:
  int pub = 1;
  int pubf() const { return 2; }
  static int spub;
protected:
  int prot = 3;
  static int sprot;
  typedef int T;
  enum { K = 5 };
private:
  int priv = 4;
};
int B::spub = 6;
int B::sprot = 7;
struct D1 : B {                       // public by default after struct
  int f() const { return pub + prot + K; }                   // 9
  int g(const D1& o) const { return o.prot + this->B::prot + B::prot; }   // through a D1
  T t = sprot + D1::sprot + B::sprot;                         // 21
  int B::* mp() const { return &D1::prot; }                  // `&D1::prot` has type int B::*
  struct N { int h(const D1& d) const { return d.prot; } };  // a member of D1 has its access
};
class D2 : B {                        // private by default after class
public:
  int f() const { return pub + prot + spub; }                // 10
};
struct D3 : protected B {
  int f() const { return pub + pubf(); }                      // 3
};
struct E3 : D3 {
  int g() const { return pub + prot; }                        // 4: protected members of E3
};
struct D4 : private B {
  int f() const { return pub + prot; }                         // 4
};
int main() {
  int r = 0;
  D1 d1;
  if (d1.f() == 9 && d1.pub == 1 && d1.pubf() == 2 && d1.spub == 6 && D1::spub == 6) r += 1;
  if (d1.g(d1) == 9 && d1.t == 21) r += 2;
  int B::* p = d1.mp();
  if (d1.*p == 3) r += 4;
  D1::N n;
  if (n.h(d1) == 3) r += 8;
  D2 d2;
  if (d2.f() == 10) r += 16;
  D3 d3;
  E3 e3;
  if (d3.f() == 3 && e3.g() == 4) r += 32;
  D4 d4;
  if (d4.f() == 4) r += 64;
  B b;
  if (b.pub == 1 && B::spub == 6) r += 128;
  return r;
}
