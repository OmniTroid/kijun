// expect: ill-formed
// [expr.dynamic.cast]/1: T is a class type, not a pointer or reference to one
struct A { virtual ~A() {} };
int main() { A a; A b = dynamic_cast<A>(a); return 0; }
