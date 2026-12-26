// expect: ill-formed
// [expr.dynamic.cast]/2: the operand points to an incomplete class type
struct A { virtual ~A() {} }; struct I;
I* g();
int main() { A* p = dynamic_cast<A*>(g()); return p != nullptr; }
