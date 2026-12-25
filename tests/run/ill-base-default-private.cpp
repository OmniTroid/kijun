// expect: ill-formed
// [class.default.ctor]/2: the implicit default constructor is deleted, the base class default constructor being private
class A { A() {} }; struct B : A { }; int main() { B b; return 0; }
