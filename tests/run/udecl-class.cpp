// expect: exit 0
// [namespace.udecl]/1: a using-declarator names a class, which is then a type-name: in a
// simple-type-specifier, an elaborated-type-specifier ([basic.lookup.elab]/1), a base-specifier, and a
// nested-name-specifier naming its static members and member types ([class.qual]/1)
namespace N {
  struct S {
    int v;
    static int k;
    struct In { int w; };
    typedef int T;
    int get() const { return v; }
  };
  int S::k = 40;
}
using N::S;
struct D : S { int d; };
int main() {
  S a;
  a.v = 1;
  struct S b = a;
  D d;
  d.v = 2;
  d.d = 3;
  S::In in;
  in.w = 4;
  S::T t = 5;
  {
    using N::S;
    S c;
    c.v = 6;
    if (c.get() + b.get() + d.get() + d.d + in.w + t + S::k != 61) return 1;
  }
  return 0;
}
