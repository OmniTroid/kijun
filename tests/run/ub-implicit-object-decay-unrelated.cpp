// expect: undefined
// [conv.array]/1, [intro.object]/10, /13 (S73): an access through float* chose an array of float at the start of storage operator
// new returned; an int[2] there would have the address of the float object without either being nested within the other
#include <new>
using A = int[2];
int main() {
  void* p = operator new(2 * sizeof(int));
  float* f = static_cast<float*>(p);
  *f = 1.0f;
  A* pa = static_cast<A*>(p);
  int* e = *pa;
  int r = e == nullptr;
  operator delete(p);
  return r;
}
