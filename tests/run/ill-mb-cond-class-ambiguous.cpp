// expect: ill-formed
// [expr.cond]/4.1: the lvalue D can be converted to "lvalue reference to A", binding directly; the
// conversion is applied and is ill-formed, A being an ambiguous base of D ([dcl.init.ref]/5)
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int g = 1;
int main() { D d; A a; A& r = g ? a : d; return r.a; }
