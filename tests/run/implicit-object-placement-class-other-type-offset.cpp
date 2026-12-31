// expect: exit 0
// [basic.life]/2, [intro.object]/2 (S73): a placement new-expression of another type in the storage of the second element of
// the array the object of class type placed first at the start of storage operator new returned is the first element of
// (S71's classAround): an object of its own in that region, the object at the start keeping its lifetime
#include <new>
struct X { int a; int b; };
int main() {
  void* p = operator new(4 * sizeof(X));
  X* x = new (p) X{1, 2};
  X* y = x + 1;
  float* f = new (y) float(1.5f);
  int r = *f == 1.5f ? 0 : 1;
  r += x->a + x->b;
  operator delete(p);
  return r - 3;
}
