// expect: ill-formed
// [expr.dynamic.cast]/1: T is a reference to an incomplete class type
struct B { virtual ~B() {} };
struct I;
int main() { B b; dynamic_cast<I&>(b); return 0; }
