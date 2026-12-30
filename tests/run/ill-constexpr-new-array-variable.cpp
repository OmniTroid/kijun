// expect: ill-formed
// [dcl.constexpr]/6, [expr.const.core]/2 (S64): a constexpr pointer initialized by an array new-expression
constexpr int* p = new int[2];
int main() { return 0; }
