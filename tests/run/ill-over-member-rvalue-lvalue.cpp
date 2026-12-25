// expect: ill-formed
// [over.match.funcs.general]/4: the implicit object parameter of `f() &&` is an rvalue reference,
// which an lvalue does not bind ([dcl.init.ref]/5.4.4); no candidate is viable.
struct X { int f() && { return 1; } };
int main() { X x; return x.f(); }
