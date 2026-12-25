// expect: exit 63
// [class.nest]/1, [class.mem.general]/5, /10, /11, [class.access.nest]/1, [basic.lookup.qual]:
// nested classes defined in their class, named qualified and unqualified; a nested class's
// member function body is a complete-class context of the enclosing class
int y;
struct Enclose {
  int x;
  static int s;
  struct Inner {
    int v;
    void f(int i) {
      int a = sizeof(x);      // an unevaluated operand names Enclose::x
      s = i + a;              // Enclose::s
      y = i;                  // the global y
      v = later() + k;        // members of Enclose declared after Inner
    }
    void g(Enclose* p, int i) { p->x = i; }
    struct Deep { int d; int twice() const { return 2 * d; } };
  };
  Inner in;
  Inner::Deep deep;
  static int later() { return 10; }
  static const int k = 5;
};
int Enclose::s = 0;
class Outer {
  int secret = 7;
  class Hidden { public: int h; };
public:
  struct Peek {
    int look(const Outer& o) const { return o.secret; }   // [class.access.nest]/1
    Hidden make() const { return Hidden{3}; }
  };
  int use() const { Hidden h = Peek().make(); return h.h; }
};
int main() {
  int r = 0;
  Enclose e{};
  e.in.f(3);
  if (Enclose::s == 7 && y == 3 && e.in.v == 15) r += 1;
  e.in.g(&e, 9);
  if (e.x == 9) r += 2;
  Enclose::Inner::Deep dd = {21};
  if (dd.twice() == 42 && sizeof(Enclose::Inner) == sizeof(int)) r += 4;
  Outer o;
  Outer::Peek pk;
  if (pk.look(o) == 7) r += 8;
  if (o.use() == 3) r += 16;
  struct Local { struct In { int q; } in; } loc = {{5}};
  Local::In li = loc.in;
  if (li.q == 5) r += 32;
  return r;
}
