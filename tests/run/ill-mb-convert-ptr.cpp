// expect: ill-formed
// [conv.ptr]/3, [class.member.lookup]/10: a conversion to an ambiguous base class is ill-formed
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; A* pa = &d; return pa != 0; }
