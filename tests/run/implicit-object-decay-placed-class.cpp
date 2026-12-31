// expect: exit 0
// [conv.array]/1, [intro.object]/2, /13 (S73): the object of class type a placement new-expression created first at the start of
// storage operator new returned for two of them is the first element of the array of two implicit object creation may have
// created there (S71's classAround), which the glvalue of type S[2] designating the start designates
#include <new>
struct S { int a; int b; };
using A = S[2];
int main() {
  void* p = operator new(2 * sizeof(S));
  S* s = new (p) S{1, 2};
  A* pa = static_cast<A*>(p);
  S* e = *pa;
  e[1].a = 3;
  int r = e[0].a + e[1].a + s->b;
  operator delete(p);
  return r - 6;
}
