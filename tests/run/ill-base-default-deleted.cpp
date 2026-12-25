// expect: ill-formed
// [class.default.ctor]/2: the implicit default constructor is deleted, the base class default constructor being deleted
struct A { A() = delete; }; struct B : A { int b = 0; }; int main() { B b; return b.b; }
