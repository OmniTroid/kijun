// expect: ill-formed
// [over.best.ics.general]/2, [conv.mem]/2: the implicit conversion sequence to `int D::*` is formed
// though A is an inaccessible base class of D, and the call that selects it necessitates the conversion
struct A { int a; };
struct D : private A { };
int f(int D::*) { return 1; }
int f(double) { return 2; }
int main() { return f(&A::a); }
