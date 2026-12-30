// expect: exit 0
// [intro.object]/14, /16, [basic.life]/9, /10 (S68, docs/UNCLEAR.md): a pointer converted from operator new's result before the
// placement new-expression: it points to an implicitly created S that the new S transparently replaces, so it designates the
// new S (MODEL.md 9.1's S68 [D]: the pointer to the storage's start, resolved by its type at the access)
#include <new>
struct S { int v; };
int main() { void* p = operator new(sizeof(S)); S* r = static_cast<S*>(p); new (p) S{4}; int x = r->v; operator delete(p); return x - 4; }
