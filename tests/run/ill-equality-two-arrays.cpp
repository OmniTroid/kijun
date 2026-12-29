// expect: ill-formed
// [expr.eq]/1, /2: the array-to-pointer conversion is performed on an operand only if the other is a pointer or a null
// pointer constant, so two operands of array type stay arrays, and the converted operands shall have scalar type (before
// S54 both were converted, and the program was accepted)
int a[2], b[2];
int main() { return a == b; }
