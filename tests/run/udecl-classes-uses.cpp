// expect: exit 0
// [namespace.udecl]/1: classes named by using-declarations used as bases, in virtual calls, thrown and
// caught by that name ([except.handle]/3), and as the target of dynamic_cast ([expr.dynamic.cast])
namespace N {
  struct B { virtual int f() const { return 1; } virtual ~B() { } };
  struct D : B { int f() const override { return 2; } };
  struct E { int code; };
}
using N::B;
struct X : B { int f() const override { return 3; } };
int main() {
  using N::D;
  using N::E;
  D d;
  X x;
  const B& rb = d;
  const B* px = &x;
  int r = rb.f() * 10 + px->f();
  const D* pd = dynamic_cast<const D*>(&rb);
  if (!pd || dynamic_cast<const D*>(px)) return 1;
  try {
    E e;
    e.code = 4;
    throw e;
  } catch (E& c) {
    r = r * 10 + c.code;
  }
  return r == 234 ? 0 : 2;
}
