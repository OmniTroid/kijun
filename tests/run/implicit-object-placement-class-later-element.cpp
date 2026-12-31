// expect: exit 7
// [intro.object]/2, [basic.life]/9, /10 (S73): a placement new-expression of the class's own type into the second element of the
// array the object placed first at the start of storage operator new returned is the first element of (S71's classAround)
// transparently replaces that element: names and pointers to it designate the new object
#include <new>
struct X { int a; int b; };
int main() {
  void* p = operator new(4 * sizeof(X));
  X* x = new (p) X{1, 2};
  X* y = new (x + 1) X{3, 4};
  int r = y->a + x[1].b;
  operator delete(p);
  return r;
}
