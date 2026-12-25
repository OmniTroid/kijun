// expect: ill-formed
// [expr.arith.conv]/1: two different enumeration types
enum A { a }; enum B { b }; int main() { return a == b; }
