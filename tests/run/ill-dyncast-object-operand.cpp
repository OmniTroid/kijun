// expect: ill-formed
// [expr.dynamic.cast]/2: to a pointer type, the operand is an object of class type, not a pointer
struct A { virtual ~A() {} };
int main() { A a; A* p = dynamic_cast<A*>(a); return p != nullptr; }
