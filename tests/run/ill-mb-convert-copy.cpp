// expect: ill-formed
// [dcl.init.general]/16.6.2.1: copying an object of an ambiguous base class binds the copy
// constructor's reference to it ([dcl.init.ref]/5, [class.member.lookup]/10)
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; A a = d; return 0; }
