// expect: ill-formed
// [class.default.ctor]/2: the defaulted default constructor of C is deleted, its second base class
// having no default constructor
struct A { };
struct B { B(int) { } };
struct C : A, B { };
int main() { C c; return 0; }
