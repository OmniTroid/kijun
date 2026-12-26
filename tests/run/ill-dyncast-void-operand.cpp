// expect: ill-formed
// [expr.dynamic.cast]/2: the operand is a pointer to void, not to a class type
struct A { virtual ~A() {} };
int main() { A a; void* v = &a; A* p = dynamic_cast<A*>(v); return p != nullptr; }
