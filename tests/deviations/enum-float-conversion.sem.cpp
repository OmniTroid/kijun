// expect: ill-formed
// [expr.arith.conv]/1: an enumeration and a floating-point operand
enum E { A = 2 }; int main() { double d = A + 1.5; return d * 2; }
