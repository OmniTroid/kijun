// expect: ill-formed
// [over.best.ics.general]/12: int converts to A by A(long) or A(double), neither better, so the
// argument's sequence is the ambiguous conversion sequence, which keeps f(A, int) viable; it ranks
// as a user-defined sequence indistinguishable from that to C, so f(A, int) is better than
// f(C, long) by its second argument, and selecting it makes the call ill-formed.
struct A { A(long) {} A(double) {} };
struct C { C(int) {} };
int f(A, int) { return 1; }
int f(C, long) { return 2; }
int main() { return f(1, 1); }
