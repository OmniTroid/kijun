// expect: ill-formed
// [class.copy.ctor]/10: the implicit copy constructor is deleted, the base class copy constructor being private
class A { A(const A&) {} public: A() {} }; struct B : A { }; int main() { B b; B c = b; return 0; }
