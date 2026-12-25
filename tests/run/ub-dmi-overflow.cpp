// expect: undefined: signed integer overflow
// [expr.pre]/4: overflow in a default member initializer
int g = 1; struct S { int a = 2147483647 + g; }; int main() { S s; return s.a; }
