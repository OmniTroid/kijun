// expect: ill-formed
// [over.best.ics.general]/2 (note): access does not affect the sequence; B* to A* beats B* to void*
// ([over.ics.rank]/4.4) though A is a private base, so the selected call is ill-formed
// ([conv.ptr]/3, [class.access.base]/4)
struct A { int a; };
class B : A {};
int f(A*) { return 1; }
int f(void*) { return 2; }
int main() { B b; return f(&b); }
