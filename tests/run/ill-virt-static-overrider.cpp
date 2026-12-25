// expect: ill-formed
// [I] [class.virtual]/2 with [basic.scope.scope]/4: a static member function of the same name and
// parameters corresponds to the virtual function and so overrides it, and would be virtual, which only
// a non-static member function is (/1; /11 and [class.static.mfct]/2, notes)
struct B { virtual void f(); };
struct D : B { static void f(); };
void B::f() {}
void D::f() {}
int main() { return 0; }
