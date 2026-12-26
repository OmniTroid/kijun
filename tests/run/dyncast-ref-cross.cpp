// expect: exit 0
// [expr.dynamic.cast]/9, the second step: a cross cast to a sibling base class of the most derived
// object; through virtual base classes, the shared subobject's ([class.mi]/6)
#include <typeinfo>
extern "C" int putchar(int);
void out(const char* s) { while (*s) putchar(*s++); putchar('\n'); }
struct L { virtual ~L() {} int l = 1; };
struct R { virtual ~R() {} int r = 2; };
struct D : L, R { int d = 3; };
struct V { virtual ~V() {} };
struct X : virtual V { int x = 4; };
struct Y : virtual V { int y = 5; };
struct Z : X, Y { };
int main() {
  D d;
  L& l = d;
  R& r = dynamic_cast<R&>(l);
  out(r.r == 2 && &r == static_cast<R*>(&d) ? "cross" : "bad");
  Z z;
  V& v = z;
  X& x = dynamic_cast<X&>(v);
  Y& y = dynamic_cast<Y&>(x);
  out(x.x == 4 && y.y == 5 ? "virtual" : "bad");
  Z& w = dynamic_cast<Z&>(v);
  out(&w == &z ? "most derived" : "bad");
  return 0;
}
