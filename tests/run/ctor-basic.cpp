// expect: exit 255
// Constructors ([class.ctor]): the initialization forms select them ([dcl.init.general]/16,
// [over.match.ctor], [over.match.copy], [over.match.list]); a mem-initializer
// direct-initializes its member ([class.base.init]/7) and takes precedence over a default
// member initializer (/12); `this` and member functions in a constructor
struct P {
  int x, y;
  P() : x(0), y(0) {}
  P(int a, int b) : x(a), y(b) {}
  explicit P(int a) : x(a), y(-a) {}
  int sum() const { return x + y; }
};
struct D {
  int a = 100;
  int b = 7;
  D(int v) : a(v) {}            // b from its default member initializer
  D(int v, int w) { a = v; b = w + twice(); }
  int twice() const { return a * 2; }
};
struct Self { Self* me; int v; Self(int k) : me(this), v(k) {} };
struct Out { int k; Out(int); };
Out::Out(int v) : k(v + 1) {}   // defined outside its class ([class.mfct]/2)
int main() {
  int r = 0;
  P a;
  P b(1, 2);
  P c{3, 4};
  P d = {5, 6};
  P e(7);                        // direct-initialization: the explicit constructor
  P f = P(8);
  if (a.sum() == 0 && b.sum() == 3 && c.sum() == 7 && d.sum() == 11 && e.sum() == 0 && f.x == 8) r += 1;
  if (P(2, 3).sum() == 5 && P{4, 5}.sum() == 9 && P().sum() == 0 && P{}.sum() == 0) r += 2;
  D g(5);
  if (g.a == 5 && g.b == 7) r += 4;
  D h(3, 1);
  if (h.a == 3 && h.b == 7) r += 8;
  Self s(9);
  if (s.me == &s && s.v == 9) r += 16;
  Self t = Self(4);              // the prvalue initializes t ([dcl.init.general]/16.6.1)
  if (t.me == &t) r += 32;
  Out o = 4;                     // copy-initialization by a converting constructor
  if (o.k == 5) r += 64;
  int i(5), j{6};
  if (i + j == 11) r += 128;
  return r;
}
