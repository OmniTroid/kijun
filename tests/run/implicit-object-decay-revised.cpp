// expect: exit 0
// [conv.array]/1, [intro.object]/13, /14 (S73): an access through int* chose int[4] at the start of storage for four ints, used
// only through the start; the glvalue of type int[2] designating the start revises the choice to int[2][2], the int written first
// the first element of its first element
#include <new>
using A = int[2];
int main() {
  void* p = operator new(4 * sizeof(int));
  int* q = static_cast<int*>(p);
  *q = 5;
  A* pa = static_cast<A*>(p);
  int* e = *pa;
  e[1] = 2;
  int r = e[0] + e[1] + *q;
  operator delete(p);
  return r - 12;
}
