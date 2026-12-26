// expect: ill-formed
// [dcl.enum]/5, [expr.const.core]/2: a member enumerator's value is an integral constant expression;
// a call of a static member function that is not constexpr is not one
struct S { static int f() { return 1; } enum { N = f() }; };
int main() { return 0; }
