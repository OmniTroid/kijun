// expect: ill-formed
// [over.match.funcs.general]/5 lets an rvalue bind the implicit object parameter only without a
// ref-qualifier; with `&` it is an lvalue reference to non-const, which a prvalue does not bind.
struct X { int f() & { return 1; } };
int main() { return X().f(); }
