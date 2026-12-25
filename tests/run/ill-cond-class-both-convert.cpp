// expect: ill-formed
// [expr.cond]/4: A converts to B by B(const A&) and B to A by A(const B&): both sequences can be
// formed, so the program is ill-formed.
struct B;
struct A { A() {} A(const B&) {} };
struct B { B() {} B(const A&) {} };
int argc = 1;
int main() { A a; B b; (void)(argc ? a : b); return 0; }
