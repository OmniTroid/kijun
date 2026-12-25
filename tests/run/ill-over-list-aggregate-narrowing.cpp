// expect: ill-formed
// [over.ics.list]/8 (example): f(A) is selected for {1.5}, the narrowing then makes the
// initialization of the parameter ill-formed
struct A { int m1; double m2; };
int f(A) { return 1; }
int f(int*) { return 2; }
int main() { return f({1.5}); }
