// expect: ill-formed
// [over.match.funcs.general]/4, /5: with the ref-qualifier `&` the implicit object parameter is
// `X&`, which the prvalue X() does not bind ([dcl.init.ref]/5); no assignment operator is viable.
struct X { X& operator=(const X&) & { return *this; } };
int main() { X x; X() = x; return 0; }
