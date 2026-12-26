// expect: ill-formed
// [expr.dynamic.cast]/2: the operand is a pointer to int
struct A { virtual ~A() {} };
int main() { int i = 0; A* p = dynamic_cast<A*>(&i); return p != nullptr; }
