// expect: ill-formed
// [expr.dynamic.cast]/1: a pointer to int is not a pointer to a class type or to cv void
struct A { virtual ~A() {} };
int main() { A a; int* p = dynamic_cast<int*>(&a); return p != nullptr; }
