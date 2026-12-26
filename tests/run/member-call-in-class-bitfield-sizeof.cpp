// expect: exit 108
// [class.bit]/1, [dcl.enum]/5, [expr.sizeof]/1: a bit-field width and a member enumerator's value
// that are `sizeof` of calls of a static member function declared before them, constant expressions
// whose operands are unevaluated; the function needs no definition ([basic.def.odr]/12)
struct S { static long f(); int b : sizeof(S::f()); enum { N = sizeof(f()) }; };
int main() { S s{}; s.b = 100; return s.b + S::N; }
