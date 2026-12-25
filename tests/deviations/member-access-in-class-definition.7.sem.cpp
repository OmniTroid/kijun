// expect: exit 21
// [expr.ref]/5, [class.member.lookup]/4: through two base classes, from a class being defined
struct A { char a; };
struct B : A { short b; };
struct S : B { static S* p; static const int n = sizeof(p->a) + sizeof(p->b) * 10; };
int main() { return S::n; }
