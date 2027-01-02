// expect: exit 39
// [expr.static.cast]/1, /2, /3, /5, [expr.cast]/4, [expr.type.conv]/2 (S90): casts to rvalue reference types are xvalues: of an
// lvalue (/3, the object or its base class subobject), of an xvalue (/5, binding directly), of a prvalue (/5, a temporary), a
// downcast of an lvalue and of an xvalue (/2), in C-style and functional notation
struct B { int v; };
struct D : B { int w; };
using R = int&&;
int main() {
  int i = 1;
  int&& a = static_cast<int&&>(i);
  const int&& b = static_cast<const int&&>(1);
  D d{};
  d.w = 4;
  B& br = d;
  D&& c = static_cast<D&&>(br);
  D&& e = static_cast<D&&>(static_cast<B&&>(br));
  int j = 3;
  int&& f = (int&&)j;
  int&& g = R(j);
  g = 5;
  B&& h = static_cast<B&&>(d);
  h.v = 3;
  int&& k = static_cast<int&&>(static_cast<int&&>(i));
  const D&& cd = static_cast<const D&&>(d);
  B bb{2};
  B&& q = B(bb);
  return a + b + c.w + e.w + f + g + d.v + k + cd.w + q.v + 9;
}
