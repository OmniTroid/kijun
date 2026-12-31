// expect: undefined
// [expr.add]/6, [intro.object]/10 (S73): an access through S* chose an array of S at the start of storage operator new returned;
// pointer arithmetic through float* there needs an object of a type similar to float at the start, whose address no float can have
// beside the S object
#include <new>
struct S { int a; int b; };
int main() { void* p = operator new(sizeof(S)); S* s = static_cast<S*>(p); s->a = 1; float* f = static_cast<float*>(p); float* g = f + 1; operator delete(p); return g != f ? 0 : 1; }
