// expect: ill-formed
// [expr.dynamic.cast]/1: a pointer to a pointer to void is not a pointer to cv void
struct A { virtual ~A() {} };
int main() { A a; A* q = &a; void** p = dynamic_cast<void**>(&q); return p != nullptr; }
