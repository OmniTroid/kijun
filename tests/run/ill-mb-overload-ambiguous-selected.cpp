// expect: ill-formed
// [over.ics.rank]/4.4: D* to A* is better than D* to void*, so g(A*) is selected, and the call is
// ill-formed, A being an ambiguous base of D ([conv.ptr]/3, [over.best.ics.general]/2)
struct A { }; struct B : A { }; struct C : A { }; struct D : B, C { };
int g(A*) { return 1; }
int g(void*) { return 2; }
int main() { D d; return g(&d); }
