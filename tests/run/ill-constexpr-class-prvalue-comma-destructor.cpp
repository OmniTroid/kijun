// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2, [class.temporary]/4: the discarded left operand's temporary has a
// user-provided destructor, invoked at the end of the full-expression: an invocation of a non-constexpr function
struct S { int v; };
struct T { int v; ~T() {} };
constexpr S s = (T{1}, S{2});
int main() { return s.v; }
