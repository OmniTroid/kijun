// expect: exit 0
// [conv.array]/1, [intro.object]/13 (S73): an access through int* chose the maximal array of int, int[2], at the start of storage
// operator new returned for two ints; the glvalue of type int[2] designating the start is that array, the result a pointer to its
// first element
#include <new>
using A = int[2];
int main() {
  void* p = operator new(2 * sizeof(int));
  int* q = static_cast<int*>(p);
  *q = 1;
  A* pa = static_cast<A*>(p);
  int* e = *pa;
  e[1] = 2;
  int r = e[0] + e[1];
  operator delete(p);
  return r - 3;
}
