// expect: exit 10
// [intro.object]/2, /13's note, [basic.life]/1 (S71): the member of a class that is not an implicit-lifetime class of an aggregate
// implicit object creation created is created by a placement new-expression ([intro.object]/2: its storage exactly overlays the
// member's, the aggregate within its lifetime), read through the old name and the new pointer, and destroyed by an explicit
// destructor call; nothing destroys the aggregate (dynamic storage duration)
#include <new>
int d = 0;
struct S { int a; ~S() { ++d; } };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; S* s = new (&w->s) S{4}; int r = w->s.a + s->a + w->x; w->s.~S(); operator delete(w); return r + d; }
