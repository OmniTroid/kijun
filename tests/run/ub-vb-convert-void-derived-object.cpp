// expect: undefined: a pointer that does not point to an object of the derived class converted to a base class [conv.ptr]/3, [defns.undefined]
// [conv.ptr]/3, [expr.static.cast]/12: pd, cast from a void* that points to e, an object of the class E
// derived from D, points to e, not to its D subobject: E has a virtual base class, so it is not
// standard-layout and its D subobject is not pointer-interconvertible with it ([basic.compound]/7).
// e's type is not similar to D ([conv.qual]), so converting pd to V*, a virtual base class, is
// undefined; through the implicit conversion E* to D*, which points to the D subobject, it is defined
// (vb-convert-void-ok.cpp). Clang's and GCC's binaries happen to find V.
struct V { int v = 1; };
struct D : virtual V { int d = 2; };
struct E : D { int e = 3; };
int main() {
  E e;
  void* p = &e;
  D* pd = static_cast<D*>(p);
  V* pv = pd;
  return pv->v;
}
