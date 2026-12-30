// expect: exit 4
// [expr.static.cast]/12, [intro.object]/14, /16, [basic.life]/9 (S67, docs/UNCLEAR.md): the pointer operator new returned,
// converted to S* after a placement new-expression created an S at the start of the storage, points to that S (MODEL.md 9.1's
// S67 [I]: the suitable created object implicit object creation chose is transparently replaceable by it)
#include <new>
struct S { int v; };
int main() { void* p = operator new(sizeof(S)); new (p) S{4}; S* r = static_cast<S*>(p); int x = r->v; operator delete(p); return x; }
