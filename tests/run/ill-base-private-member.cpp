// expect: ill-formed
// [class.access.base]/1 (footnote): a private member of the base is not accessible in the derived class
struct B { private: int p = 1; }; struct D : B { int f() { return p; } }; int main() { D d; return d.f(); }
