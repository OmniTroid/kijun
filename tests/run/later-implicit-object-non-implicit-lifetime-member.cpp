// expect: not in the reference yet
// [intro.object]/13's note (S68): an implicit-lifetime aggregate with a member of a class that is not an implicit-lifetime class:
// implicit object creation creates the aggregate without starting that member's lifetime, which the machine's objects do not
// represent
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; int r = w->x; operator delete(w); return r - 1; }
