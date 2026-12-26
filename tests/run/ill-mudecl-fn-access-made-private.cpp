// expect: ill-formed
// [namespace.udecl]/16: the public B::f named by a private using-declarator of D is a private member as
// named in D
class B { public: int f() { return 1; } };
class D : public B { using B::f; };
int main() { D d; return d.f(); }
