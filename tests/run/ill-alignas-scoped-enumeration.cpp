// expect: ill-formed
// [dcl.align]/2, [expr.const.core] (S77): an integral constant expression is of integral or unscoped enumeration type
enum class E { a = 8 };
alignas(E::a) int x;
int main() { return 0; }
