// expect: ill-formed
// [expr.dynamic.cast]/1: to void* from a pointer to const
struct A { virtual ~A() {} };
int main() { const A* ap = nullptr; void* a = dynamic_cast<void*>(ap); return a != nullptr; }
