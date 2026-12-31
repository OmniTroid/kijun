// expect: exit 0
// [conv.array]/1, [intro.object]/2, /13 (S73): the int a placement new-expression created first at the start of storage
// operator new returned for two ints is the first element of the int[2] implicit object creation may have created there, which
// the glvalue of type int[2] designating the start designates
#include <new>
using A = int[2];
int main() {
  void* p = operator new(2 * sizeof(int));
  int* q = new (p) int(3);
  A* pa = static_cast<A*>(p);
  int* e = *pa;
  e[1] = 4;
  int r = e[0] + e[1] + *q;
  operator delete(p);
  return r - 10;
}
