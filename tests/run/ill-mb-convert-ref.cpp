// expect: ill-formed
// [dcl.init.ref]/5, [class.member.lookup]/10: binding a reference to an ambiguous base class
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; A& ra = d; return 0; }
