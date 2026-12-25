// expect: undefined: signed integer overflow
// [expr.pre]/4: overflow in a mem-initializer
struct S { int a; S(int x) : a(x * 2) {} }; int main() { S s(2000000000); return s.a; }
