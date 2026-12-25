// expect: exit 14
// Objects of a class with virtual base classes with static and automatic storage duration, as array
// elements, members, by-value parameters (copied by the implicit copy constructor, the virtual base
// once, [class.copy.ctor]/15) and temporaries bound to a reference ([class.temporary]/6): each a most
// derived object, constructed with its virtual base first and destroyed with it last
extern "C" int putchar(int);
struct V { int v; V() : v(1) { putchar('V'); } V(const V& o) : v(o.v + 1) { putchar('c'); } ~V() { putchar('v'); } };
struct A : virtual V { int a = 2; };
struct B : virtual V { int b = 3; };
struct D : A, B { int d = 4; };
D g;
int take(D x) { return x.v; }
struct S { D m; D arr[2]; };
int main() {
  D s;
  S st;
  D a[2];
  int r = g.v + s.v + st.m.v + st.arr[1].v + a[1].v;
  putchar('\n');
  r += take(g);
  putchar('\n');
  const D& t = D();
  r += t.v;
  putchar('\n');
  return r + 6;
}
