// expect: ill-formed
// [namespace.udecl]/16: an inherited private constructor is accessible only where it would be to construct an
// object of its class
struct B { int v; private: B(int x) : v(x) { } public: B() : v(0) { } };
struct D : B { using B::B; };
int main() { D d(3); return d.v; }
