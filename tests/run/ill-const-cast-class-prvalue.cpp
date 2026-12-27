// expect: ill-formed
// [expr.const.cast]/4: a class prvalue is not an lvalue
struct S { int a; };
int main() { S& r = const_cast<S&>(S{1}); (void)r; }
