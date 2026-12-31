// expect: exit 0
// [basic.life]/2, [intro.object]/2 (S73): pointer arithmetic from the object of class type a placement new-expression created
// first at the start of storage operator new returned made it the first element of an array (S71's classAround); after its
// lifetime ended, a placement new-expression of another type at the start reuses that storage, ending the array's lifetime
#include <new>
struct X { int a; int b; };
int main() {
  void* p = operator new(4 * sizeof(X));
  X* x = new (p) X{1, 2};
  X* y = x + 1;
  x->~X();
  float* f = new (p) float(1.5f);
  int r = *f == 1.5f ? 0 : 1;
  operator delete(p);
  return r + (y != x ? 0 : 2);
}
