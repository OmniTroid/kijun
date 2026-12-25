// expect: exit 2
// [over.best.ics.general]/12: the ambiguous conversion sequence of the first argument to A is
// indistinguishable from the user-defined sequence to C; the second argument decides for f(C, int).
struct A { A(long) {} A(double) {} };
struct C { C(int) {} };
int f(A, long) { return 1; }
int f(C, int) { return 2; }
int main() { return f(1, 1); }
