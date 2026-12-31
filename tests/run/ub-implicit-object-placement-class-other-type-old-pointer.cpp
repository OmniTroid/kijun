// expect: undefined
// [basic.life]/2, /8 (S73): a placement new-expression of another type reused the storage of the second element of the array the
// object placed first at the start of storage operator new returned is the first element of (S71's classAround): the element's
// lifetime ended, and an access through a pointer to it is undefined
#include <new>
struct X { int a; int b; };
int main() {
  void* p = operator new(4 * sizeof(X));
  X* x = new (p) X{1, 2};
  X* y = x + 1;
  y->a = 5;
  new (y) float(1.5f);
  int r = y->a;
  operator delete(p);
  return r;
}
