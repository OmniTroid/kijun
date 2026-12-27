// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2: the selected operand's member initializer reads a temporary whose class has a
// user-provided destructor, invoked at the end of the full-expression
struct S { int v; };
struct T { int v; ~T() {} };
constexpr S s = true ? S{T{1}.v} : S{2};
int main() { return s.v; }
