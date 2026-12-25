// expect: ill-formed
// [expr.add]/2: subtraction of pointers to a derived and a base class
struct B { int b = 0; }; struct D : B { }; int main() { D d[2]; B* p = d; return &d[1] - p; }
