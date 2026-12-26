// expect: ill-formed
// [expr.dynamic.cast]/2: also for a cast /4 makes the implicit conversion to a base class
struct A { int a = 0; };
struct B : A { };
int main() { return dynamic_cast<const A&>(B()).a; }
