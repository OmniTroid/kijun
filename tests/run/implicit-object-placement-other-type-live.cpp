// expect: exit 0
// [basic.life]/2, [intro.object]/13 (S69; before, not in the reference yet): a placement new-expression of a float at the start of
// storage holding an int implicit object creation created, within its lifetime: the float reuses the storage, ending the int's
// lifetime
#include <new>
int main() { void* p = operator new(4); int* q = static_cast<int*>(p); *q = 1; float* f = new (p) float(1.5f); float r = *f; operator delete(p); return r == 1.5f ? 0 : 1; }
