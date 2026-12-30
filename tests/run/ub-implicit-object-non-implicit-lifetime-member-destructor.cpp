// expect: undefined
// [basic.life]/7, [intro.object]/13's note (S71): a destructor called for the member of a class that is not an implicit-lifetime
// class of an aggregate implicit object creation created, whose lifetime has not begun under any choice
struct S { int a; ~S() {} };
struct W { S s; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; w->s.~S(); operator delete(w); return 0; }
