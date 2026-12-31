// expect: undefined
// [conv.array]/1, [intro.object]/10, [expr.add]/4 (S73): arithmetic through int* used four elements of the array of int chosen at
// the start of storage operator new returned; an int[2] at the start would make q + 3 point past the array the int at the start
// is an element of, or have that int's address without either being nested within the other
#include <new>
using A = int[2];
int main() {
  void* p = operator new(4 * sizeof(int));
  int* q = static_cast<int*>(p);
  q[3] = 1;
  A* pa = static_cast<A*>(p);
  int* e = *pa;
  int r = e == nullptr;
  operator delete(p);
  return r;
}
