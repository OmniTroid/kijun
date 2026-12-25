// expect: ill-formed
// [class.member.lookup]/8, example: `pd->a` is ambiguous, two `a`s in D; the lookup set is valid
// but A is an ambiguous base of D ([expr.ref]/9)
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
void f(D* pd) { pd->a++; }
int main() { D d; f(&d); return 0; }
