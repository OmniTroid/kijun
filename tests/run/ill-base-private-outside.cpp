// expect: ill-formed
// [class.access.base]/5: a private member of the base named through the derived class
class B { int p = 1; public: int q; }; struct D : B { }; int main() { D d; return d.p; }
