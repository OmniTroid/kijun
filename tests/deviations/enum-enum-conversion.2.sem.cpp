// expect: ill-formed
// [expr.arith.conv]/1
enum A { a }; enum B { b }; int main() { return a + b; }
