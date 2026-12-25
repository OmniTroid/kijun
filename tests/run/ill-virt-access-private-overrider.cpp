// expect: ill-formed
// [class.access.virt]/1: the access of D::f is its own, private, through an object of D
class B { public: virtual int f() { return 1; } };
class D : public B { int f() override { return 2; } };
int main() { D d; return d.f(); }
