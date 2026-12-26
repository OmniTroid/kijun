// expect: ill-formed
// [expr.dynamic.cast]/2: the operand is of type std::nullptr_t, not a pointer
struct A { virtual ~A() {} };
int main() { A* p = dynamic_cast<A*>(nullptr); return p != nullptr; }
