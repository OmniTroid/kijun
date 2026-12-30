// expect: exit 0
// [intro.object]/2, /13, [expr.add]/4, /5, [expr.rel]/4 (S71): a pointer into the object of class type a placement new-expression
// created at the start of storage for three of them, formed before arithmetic from it chose the array it is the first element
// of, keeps designating it (classAround: its allocation unchanged); differences and comparisons across the elements
#include <new>
struct S { int v; int w; };
int main() { void* p = operator new(3 * sizeof(S)); S* q = new (p) S{1, 2}; int* pv = &q->v; S* e = &q[2]; e->w = 7; *pv = 5; int r = 0;
  if (&q[2] - q == 2) r += 1; if (q < q + 1) r += 2; if (&q[0].w < &q[1].v) r += 4; if (pv == &q[0].v) r += 8; if (q + 1 - 1 == q) r += 16;
  r += q[0].v + q[2].w; operator delete(p); return r - 43; }
