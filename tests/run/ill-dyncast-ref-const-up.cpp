// expect: ill-formed
// [expr.dynamic.cast]/1: also for a cast /4 makes an implicit conversion
struct A { };
struct B : A { };
int main() { const B b; dynamic_cast<A&>(b); return 0; }
