// expect: ill-formed
// [over.match.funcs.general]/5, [over.match.oper]/3: the implicit object parameter of the `&`-qualified operator is an lvalue
// reference, which cannot bind the prvalue S{}: no viable function for S{} = b (S89)
struct S { int v; S& operator=(const S&) & = default; };
int main() { S b{2}; S{} = b; return 0; }
