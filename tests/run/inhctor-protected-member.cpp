// expect: exit 0
// [namespace.udecl]/16: in a member of D, the protected B(int) constructs the B subobject of the D object, whose
// class is D ([class.protected]/1, MODEL.md 14 [I]), as D's own constructors may
struct B { int v; protected: B(int x) : v(x) { } public: B() : v(0) { } };
struct D : B { using B::B; static int make() { D d(3); return d.v; } };
int main() { return D::make() - 3; }
