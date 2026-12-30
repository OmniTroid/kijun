// expect: not in the reference yet
// [intro.object]/14, /16, [basic.life]/9 (S67): a pointer converted from operator new's result before the placement
// new-expression: whether it points to an implicitly created object the new one transparently replaces is implicit object
// creation's choice
#include <new>
struct S { int v; };
int main() { void* p = operator new(sizeof(S)); S* r = static_cast<S*>(p); new (p) S{4}; int x = r->v; operator delete(p); return x - 4; }
