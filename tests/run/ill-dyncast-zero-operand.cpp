// expect: ill-formed
// [expr.dynamic.cast]/2: the operand is the integer 0, a null pointer constant but not a pointer
struct A { virtual ~A() {} };
int main() { A* p = dynamic_cast<A*>(0); return p != nullptr; }
