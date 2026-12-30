// expect: undefined
// [basic.life]/8, [intro.object]/13's note (S71): a copy of the aggregate implicit object creation created reads its member of a
// class that is not an implicit-lifetime class, whose lifetime has not begun
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; W c = *w; (void)c; operator delete(w); return 0; }
