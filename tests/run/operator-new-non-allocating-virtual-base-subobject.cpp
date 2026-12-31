// expect: exit 0
// [intro.object]/13, /16, [basic.compound]/5 (S76): the pointer argument points to the virtual base class subobject of d; the read
// through the result is defined with the empty set (that subobject), which the result then points to
#include <new>
struct V { int v; };
struct D : virtual V { int w; };
int main() {
  D d;
  d.v = 4;
  d.w = 5;
  V* pv = &d;
  V* q = static_cast<V*>(operator new(sizeof(V), pv));
  return q->v == 4 && q == pv && d.w == 5 ? 0 : 1;
}
