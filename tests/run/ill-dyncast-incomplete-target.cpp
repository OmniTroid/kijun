// expect: ill-formed
// [expr.dynamic.cast]/1: a pointer to an incomplete class type
struct A { virtual ~A() {} }; struct I;
int main() { A a; I* p = dynamic_cast<I*>(&a); return p != nullptr; }
