// expect: ill-formed
// [class.access.base]/5: a private member type of the base named in the derived class
struct B { private: typedef int T; }; struct D : B { T x; }; int main() { D d; d.x = 1; return d.x; }
