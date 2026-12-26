// expect: ill-formed
// [class.access.base]/5, [namespace.udecl]/16: B::f, named by D's protected using-declarator, is protected
// as named in E, so it is not accessible in main
class B { public: int f() { return 1; } };
class D : public B { protected: using B::f; };
class E : public D { };
int main() { E e; return e.f(); }
