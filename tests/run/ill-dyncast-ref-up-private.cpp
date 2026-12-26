// expect: ill-formed
// [expr.dynamic.cast]/4: ... or an inaccessible base class
struct A { virtual ~A() {} };
struct B : private A { };
int main() { B b; dynamic_cast<A&>(b); return 0; }
