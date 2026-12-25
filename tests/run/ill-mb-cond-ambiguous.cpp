// expect: ill-formed
// [expr.cond]/7, [expr.type]/4: the composite pointer type of A* and D* is A*, to which D* converts
// only through an ambiguous base ([conv.ptr]/3)
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int g = 1;
int main() { D d; B b; A* pa = &b; A* r = g ? pa : &d; return r != 0; }
