// expect: undefined
// [basic.life]/3, [intro.object]/13 (S71): the reference member of an aggregate implicit object creation created is used: no
// initialization bound it, under any choice of implicitly created objects
struct W { int& r; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; int v = w->r; operator delete(w); return v; }
