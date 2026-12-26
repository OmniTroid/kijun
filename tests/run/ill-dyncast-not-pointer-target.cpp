// expect: ill-formed
// [expr.dynamic.cast]/1: T is not a pointer or reference type
struct A { virtual ~A() {} };
int main() { A a; int p = dynamic_cast<int>(&a); return p; }
