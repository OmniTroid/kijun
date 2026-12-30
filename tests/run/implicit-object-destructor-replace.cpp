// expect: exit 0
// [class.dtor]/16, [basic.life]/9, /10, [intro.object]/2 (S68): an explicit destructor call for an implicitly created object of an
// implicit-lifetime class, then a placement new-expression of its class at the storage's start, which transparently replaces it
#include <new>
struct S { int a; };
int main() { S* s = static_cast<S*>(operator new(sizeof(S))); s->a = 1; s->~S(); new (s) S{2}; int r = s->a; operator delete(s); return r - 2; }
