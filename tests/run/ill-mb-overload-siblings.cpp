// expect: ill-formed
// [over.ics.rank]/4.4: conversions of D* to X* and to Y*, unrelated bases, are indistinguishable,
// so the call is ambiguous ([over.match.best.general]/3)
struct X { }; struct Y { }; struct D : X, Y { };
int f(X*) { return 1; }
int f(Y*) { return 2; }
int main() { D d; return f(&d); }
