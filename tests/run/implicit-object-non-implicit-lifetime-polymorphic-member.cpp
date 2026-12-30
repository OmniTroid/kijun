// expect: exit 7
// [intro.object]/13's note, [class.prop]/8 (S71): an aggregate with a member of a polymorphic class (not an implicit-lifetime
// class) is an implicit-lifetime class; implicit object creation creates it without starting the member's lifetime, which the
// placement new-expression then begins, its virtual call defined
#include <new>
struct P { virtual int f() { return 6; } };
struct W { int x; P p; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; new (&w->p) P; int r = w->p.f() + w->x; operator delete(w); return r; }
