// expect: ill-formed
// [class.access.base]/5: a protected member named outside the classes
struct B { protected: int p = 1; }; struct D : B { }; int main() { D d; return d.p; }
