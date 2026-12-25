// expect: ill-formed
// [expr.cond]/4: int converts to A by A(long) or A(double), neither better: the ambiguous conversion
// sequence ([over.best.ics.general]/12) makes the program ill-formed.
struct A { int v; A(long) : v(1) {} A(double) : v(2) {} };
int argc = 1;
int main() { A a(1L); return (argc ? a : 1).v; }
