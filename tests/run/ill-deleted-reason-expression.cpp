// expect: ill-formed: line 3: the parenthesized operand of a deleted-function-body is an unevaluated-string ([dcl.fct.def.general]/1)
// [dcl.fct.def.general]/1: the operand of `= delete ( ... )` is an unevaluated-string, not an expression (S86)
struct S { ~S() = delete(1); };
int main() {}
