// expect: ill-formed
// [class.member.lookup]/4, [class.access.general]/4: in the scope of D the lookup of T finds the private
// member type of B, whatever its access, so T does not denote the variable T; naming the type there
// is ill-formed.
struct B { private: typedef int T; };
int T = 5;
struct D : B { int f() { return T; } };
int main() { D d; return d.f(); }
