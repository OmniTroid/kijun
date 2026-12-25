// expect: exit 63
// A default member initializer makes a reference or const member default-initializable
// ([class.default.ctor]/2, [dcl.init.general]/7); classes that are not aggregates
// ([dcl.init.aggr]/1); objects with static storage duration ([basic.start.static])
int g = 3;
struct K { const int k = 4; int& r = g; };
class P {
  int v = 6;
  int w;
public:
  int sum() const { return v + w; }
  void setW(int x) { w = x; }
};
struct Q { P p; int n = 2; };
K global;
Q gq;
int main() {
  int r = 0;
  K k;
  const K ck;
  if (k.k == 4 && &k.r == &g && ck.k == 4) r += 1;
  P a;
  a.setW(1);
  if (a.sum() == 7) r += 2;
  P b{};                     // value-initialized: zero, then the default member initializers
  if (b.sum() == 6) r += 4;
  if (P().sum() == 6) r += 8;
  if (global.k == 4 && &global.r == &g) r += 16;
  if (gq.p.sum() == 6 && gq.n == 2) r += 32;
  return r;
}
