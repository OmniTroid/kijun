// expect: exit 3
// [expr.eq]/1, [expr.rel]/1: an operand of array type is converted to a pointer where the other is a pointer or (for
// equality) a null pointer constant
int a[2], b[2];
int main() { int* p = a; return (a == p) + (b != nullptr) + (a < a + 1) + (+a == b) ; }
