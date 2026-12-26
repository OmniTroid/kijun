// expect: ill-formed
// [namespace.udecl]/16, [class.access.base]/5: a protected B(int) inherited by D, outside the members of B and of
// classes derived from it
struct B { int v; protected: B(int x) : v(x) { } public: B() : v(0) { } };
struct D : B { using B::B; };
int main() { D d(3); return d.v; }
