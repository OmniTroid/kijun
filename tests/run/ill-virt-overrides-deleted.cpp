// expect: ill-formed
// [class.virtual]/17: a function that is not deleted does not override a deleted function
struct B { virtual void f() = delete; };
struct D : B { void f(); };
void D::f() {}
int main() { return 0; }
