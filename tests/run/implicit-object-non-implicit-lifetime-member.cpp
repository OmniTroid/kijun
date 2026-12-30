// expect: exit 0
// [intro.object]/13's note (S71; before, a stop): an implicit-lifetime aggregate with a member of a class that is not an
// implicit-lifetime class: implicit object creation creates the aggregate and starts the lifetime of its int member, not that of
// the member of class type (Alloc.unbegun), so the access to w->x is defined
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; int r = w->x; operator delete(w); return r - 1; }
