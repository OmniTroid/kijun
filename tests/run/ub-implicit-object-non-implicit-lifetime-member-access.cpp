// expect: undefined
// [basic.life]/8, [intro.object]/13's note (S71): implicit object creation creates the aggregate W without starting the lifetime of
// its member of a class that is not an implicit-lifetime class; under every set of implicitly created objects that member is
// outside its lifetime (no object of such a class is ever created implicitly), so the write to w->s.a is undefined
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; w->s.a = 2; int r = w->s.a; operator delete(w); return r; }
