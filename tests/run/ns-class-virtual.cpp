// expect: exit 0
// [namespace.def.general], [class.virtual]/2: classes of two namespaces, one derived from the other by
// a qualified base-specifier, with a virtual function overridden and called through the base
extern "C" int putchar(int);
namespace Shapes {
  struct Shape {
    virtual int area() const { return 0; }
    virtual ~Shape() { putchar('~'); }
  };
  int total(const Shape& a, const Shape& b) { return a.area() + b.area(); }
}
namespace Impl {
  struct Square : Shapes::Shape {
    int s;
    Square(int x) : s(x) { }
    int area() const override { return s * s; }
  };
  struct Rect final : public ::Shapes::Shape {
    int w, h;
    Rect(int a, int b) : w(a), h(b) { }
    int area() const override;
  };
  int Rect::area() const { return w * h; }
}
int main() {
  Impl::Square q(3);
  Impl::Rect r(2, 5);
  Shapes::Shape* p = &q;
  if (p->area() != 9) return 1;
  if (Shapes::total(q, r) != 19) return 2;
  if (total(q, r) != 19) return 3;   // [basic.lookup.argdep]/3: Shapes through the base class
  putchar('\n');
  return 0;
}
