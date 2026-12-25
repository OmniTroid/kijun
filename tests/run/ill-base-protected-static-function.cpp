// expect: ill-formed
// [class.access.base]/5: a protected static member function of the base named outside
struct B { protected: static int f() { return 1; } }; struct D : B { }; int main() { return D::f(); }
