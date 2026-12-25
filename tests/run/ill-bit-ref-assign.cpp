// expect: ill-formed
// [expr.assign]/1, [class.bit]/3: an assignment to a bit-field is a bit-field
struct S { int a : 3; } s; int main() { int& r = (s.a = 1); return r; }
