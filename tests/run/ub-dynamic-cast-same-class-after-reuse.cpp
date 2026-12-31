// expect: undefined
// [expr.dynamic.cast]/7, [basic.life]/2 (S75): the storage of `d` reused for a float ends its lifetime; a dynamic_cast to its
// own class of a pointer to it does not point to an object of its type within its lifetime
#include <new>
struct B { int v; };
int main() {
  B d{1};
  new (&d) float(2.0f);
  B* q = dynamic_cast<B*>(&d);
  new (&d) B{3};
  return q ? 0 : 1;
}
