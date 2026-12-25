// expect: ill-formed
// [class.access.base]/5: a public member function of a private base called through the derived class
struct B { int f() { return 1; } }; class D : B { }; int main() { D d; return d.f(); }
