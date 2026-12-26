// expect: ill-formed
// [expr.dynamic.cast]/1, /3: to the same class without its const
struct A { virtual ~A() {} };
int main() { const A* ap = nullptr; A* a = dynamic_cast<A*>(ap); return a != nullptr; }
