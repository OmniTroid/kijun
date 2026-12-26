// expect: ill-formed
// [expr.dynamic.cast]/4: the program is ill-formed if B is an ambiguous base class of D
struct A { virtual ~A() {} };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; dynamic_cast<A&>(d); return 0; }
