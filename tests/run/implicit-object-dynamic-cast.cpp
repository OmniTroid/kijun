// expect: exit 0
// [intro.object]/13, [expr.dynamic.cast]/3, /7 (S75; MODEL.md 9.4's S75 [I]): a dynamic_cast to its own class of a pointer to
// the start of storage an allocation function returned holding no object has defined behavior only if an object of the class is
// there, so implicit object creation's choice creates one (S is an implicit-lifetime class)
#include <new>
struct S { int v; };
int main() {
  void* m = operator new(sizeof(S));
  S* p = dynamic_cast<S*>(static_cast<S*>(m));
  p->v = 1;
  int r = p->v;
  operator delete(m);
  return r - 1;
}
