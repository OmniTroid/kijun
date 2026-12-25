// expect: ill-formed
// [class.member.lookup]/3: in a member function body the lookup of T finds the member type T of the
// class before the variable T of the namespace, so `return T;` names a type.
int T = 5;
struct D { typedef int T; int f() { return T; } };
int main() { D d; return d.f(); }
