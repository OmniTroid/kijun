// expect: ill-formed
// [class.copy.ctor]/10: the implicit copy constructor is deleted, the base class copy constructor being deleted
struct A { A() {} A(const A&) = delete; }; struct B : A { }; int main() { B b; B c(b); return 0; }
