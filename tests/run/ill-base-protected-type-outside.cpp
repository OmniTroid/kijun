// expect: ill-formed
// [class.access.base]/5: a protected member type named through the derived class
struct B { protected: typedef int T; }; struct D : B { }; int main() { D::T x = 1; return x; }
