// expect: ill-formed
// [expr.dynamic.cast]/1: T is a reference to a type that is not a class
struct B { virtual ~B() {} };
int main() { B b; dynamic_cast<int&>(b); return 0; }
