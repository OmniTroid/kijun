// expect: undefined
// [conv.prom]/5, [expr.assign]/6, [expr.pre]/4: a 31-bit unsigned bit-field promotes to int
struct S { unsigned u : 31; } s; int main() { s.u = 0x7fffffff; s.u *= 2; return 0; }
