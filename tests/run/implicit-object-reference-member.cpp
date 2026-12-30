// expect: exit 0
// [intro.object]/13, [class.prop]/8, [basic.life]/3 (S71): an aggregate with a reference member is an implicit-lifetime class;
// implicit object creation creates it, the reference's lifetime not begun (no initialization binds it, Alloc.unbegun), and the
// access to its int member is defined
struct W { int& r; int x; };
int main() { W* w = static_cast<W*>(operator new(sizeof(W))); w->x = 1; int r = w->x; operator delete(w); return r - 1; }
