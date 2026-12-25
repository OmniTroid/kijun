// expect: ill-formed
// [class.member.lookup]/4: the member type T of the base class hides the namespace variable T.
int T = 5;
struct B { typedef int T; };
struct D : B { int f() { return T; } };
int main() { D d; return d.f(); }
