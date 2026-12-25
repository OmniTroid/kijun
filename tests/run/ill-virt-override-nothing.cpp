// expect: ill-formed
// [class.virtual]/5: a function marked override overrides a member function of a base class
struct B { virtual void f(int); };
struct D : B { virtual void f(long) override; };
void B::f(int) {}
void D::f(long) {}
int main() { return 0; }
