// expect: ill-formed
// [class.default.ctor]/2, [dcl.fct.def.delete]/2: a defaulted default constructor is deleted, the base class default constructor being private
class A { A() {} }; struct B : A { B() = default; }; int main() { B b; return 0; }
