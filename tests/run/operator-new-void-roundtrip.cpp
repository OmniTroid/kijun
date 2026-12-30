// expect: exit 4
// [expr.static.cast]/12 (S67): the placement new-expression's result in storage operator new returned, converted to void* and
// back, points to the object it pointed to
#include <new>
struct S { int v; };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S{4}; void* v = q; S* r = static_cast<S*>(v); int x = r->v; operator delete(p); return x; }
