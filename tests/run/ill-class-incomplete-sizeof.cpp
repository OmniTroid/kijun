// expect: ill-formed
// [expr.sizeof]/1: sizeof an incomplete class
struct S; int main() { return sizeof(S); }
