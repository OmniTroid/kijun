// expect: ill-formed
// [expr.eq]/3, [expr.type]/4: comparing A* with D* converts D* to A*, an ambiguous base
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; B b; A* pa = &b; return pa == &d; }
