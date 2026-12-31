// expect: exit 0
// [conv.array]/1, [basic.life]/2 (S73): a placement new-expression of another type reused the storage after the lifetime of the
// float created first there ended; the glvalue of type int[2] designating the start designates the array member of the new object
#include <new>
struct P { int a[2]; };
using A = int[2];
using F = float;
int main() {
  void* p = operator new(sizeof(P));
  float* f = new (p) float(1.0f);
  f->~F();
  P* q = new (p) P{{1, 2}};
  A* pa = static_cast<A*>(p);
  int* e = *pa;
  int r = e[0] + e[1] + q->a[1];
  operator delete(p);
  return r - 5;
}
