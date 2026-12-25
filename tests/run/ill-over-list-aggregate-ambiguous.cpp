// expect: ill-formed
// [over.ics.list]/8, [over.ics.rank]/3.3: user-defined sequences initializing different classes by
// aggregate initialization are indistinguishable
struct A { int a, b; };
struct B { int a, b; };
int f(A) { return 1; }
int f(B) { return 2; }
int main() { return f({1, 2}); }
