// expect: ill-formed
// [expr.cond]/5, [class.bit]/3: a conditional of bit-fields is a bit-field
struct S { int a : 3; int b : 3; } s; bool c; int main() { int& r = (c ? s.a : s.b); return r; }
