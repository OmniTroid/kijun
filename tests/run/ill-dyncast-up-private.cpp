// expect: ill-formed
// [expr.dynamic.cast]/4: a cast to an inaccessible base class is ill-formed, not a run-time check
struct A { virtual void f() {} };
struct D : private A { };
int main() { D d; A* p = dynamic_cast<A*>(&d); return p != nullptr; }
