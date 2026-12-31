// expect: exit 0
// [conv.array]/1, [intro.object]/13, [expr.add]/4 (S73): pointer arithmetic on an A* (A = int[2]) chose int[2][2] at the start of
// storage operator new returned for four ints; the glvalue *(pa + 1) is the second element, and *pa the first, their
// array-to-pointer conversions pointers to their first elements
#include <new>
using A = int[2];
int main() {
  void* p = operator new(4 * sizeof(int));
  A* pa = static_cast<A*>(p);
  int* f = *(pa + 1);
  f[1] = 4;
  int* e = *pa;
  e[0] = 1;
  int r = e[0] + pa[1][1];
  operator delete(p);
  return r - 5;
}
