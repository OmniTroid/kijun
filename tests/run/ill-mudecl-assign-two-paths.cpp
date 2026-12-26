// expect: ill-formed
// [namespace.udecl]/15, [expr.ref]/9: D's using-declarator names C's assignment operators, A::operator=(int)
// among them through C's using-declarator; d = 3 selects A::operator=(int), and A is an ambiguous base of D
struct A { int v = 0; A& operator=(int x) { v = x; return *this; } };
struct B : A { };
struct C : A { using A::operator=; };
struct D : B, C { using C::operator=; };
int main() { D d; d = 3; return 0; }
