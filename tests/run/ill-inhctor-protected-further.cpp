// expect: ill-formed
// [namespace.udecl]/16, [class.protected]/1: in a member of E, derived from D, the protected B(int) would construct
// the B subobject of a D, which is neither E nor derived from E
struct B { int v; protected: B(int x) : v(x) { } public: B() : v(0) { } };
struct D : B { using B::B; };
struct E : D { static int make() { D d(3); return d.v; } };
int main() { return E::make() - 3; }
